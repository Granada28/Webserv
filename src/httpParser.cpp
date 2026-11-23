#include "../include/HttpParser.hpp"

// ────────────────────────────────────────────────────────────────────────
//  String-helper functions (file-local)
// ────────────────────────────────────────────────────────────────────────

// Converts a string to lowercase (for case-insensitive header keys)
static std::string to_lower(std::string s) {
    for (std::string::size_type i = 0; i < s.size(); ++i) {
        if (s[i] >= 'A' && s[i] <= 'Z')
            s[i] = static_cast<char>(s[i] + ('a' - 'A'));
    }
    return s;
}

// Removes leading and trailing whitespace characters
static std::string trim(const std::string &s) 
{
  size_t start = s.find_first_not_of(" \t\r\n");
  if (start == std::string::npos)
    return "";
  size_t end = s.find_last_not_of(" \t\r\n");
  return s.substr(start, end - start + 1);
}


// ────────────────────────────────────────────────────────────────────────
//  Main Logic for parsing
// ────────────────────────────────────────────────────────────────────────


void HttpParser::process(int fd) 
{
  //std::cout << "Inside Process" << std::endl;
  while (true)
  {
    switch (_state)
    {
      case PS_REQUEST_LINE:
      {
        //std::cout << "Inside PS_REQUEST_LINE" << std::endl;
        if (!parse_request_line()) //Searches for the first \r\n
          return; //error or not enough bytes have arrived yet, wait for new epolltrigger to call recv again
        break;
      }

      case PS_HEADERS:
      {
        //std::cout << "Inside PS_HEADERS" << std::endl;
        if(!parse_headers()) //Searches for \r\n\r\n
          return;
        break; 
      }

      case PS_HEADERS_COMPLETE:{
        return; //critical, always return and check state on client level, to parse ServerBlock if State HeadersComplete, then call this function agaiin to proceed
      }

      case PS_BODY_CONTENT_LENGTH:
      {
        if (!parse_body_content_length())
          return;
        break; //_state should be COMPLETE
      }

      case PS_BODY_CHUNKED:
      {
		if (!parse_body_chunked(fd))
          return;
        break; //_state should be COMPLETE
      }
      case PS_COMPLETE:
      case PS_ERROR: //should be covered already by returning false from previous functionss
      {
        return;
      }  
    }  
  }
}

void HttpParser::feed(const char* buf, size_t bytesread) {
  _input_buffer.append(buf, bytesread);
}
// ────────────────────────────────────────────────────────────────────────
//  Parsing Request Line 
// ────────────────────────────────────────────────────────────────────────

/*
** Reads the first line: "METHOD URI HTTP/VERSION\r\n"
** Validates method and HTTP version.
** Splits the URI into path + query string.
*/
bool HttpParser::parse_request_line() 
{
  size_t crlf = _input_buffer.find("\r\n");
  if (crlf == std::string::npos) 
  {
    if (_input_buffer.size() > MAX_HEADER_SIZE)
        return set_error(ERR_BAD_REQUEST); // Line too long
    return false;// Not yet complete → wait for more data
  }

  //std::cout << "End of Requestline found" << std::endl;

  std::string line = _input_buffer.substr(0, crlf);
  _input_buffer.erase(0, crlf + 2); // Remove processed bytes from buffer

  while (line.empty()){
    std::cout << "[DEBUG HTTP PARSER] Empty Requestline, ignoring" << std::endl;
    return true; // Ignore leading blank line
  }
  std::cout << "[DEBUG HTTP PARSER] Request Line: " << line << std::endl;

  std::istringstream ss(line);
  std::string method, raw_uri, version, trailing;
  if (!(ss >> method >> raw_uri >> version)|| (ss >> trailing)) //trailing to check if more than 3 tokens in request line
    return set_error(ERR_BAD_REQUEST); // Too few fields

  // Method validation: only accept known methods
  if (method != "GET" && method != "POST" && method != "DELETE" &&
      method != "PUT" && method != "HEAD" && method != "OPTIONS" &&
      method != "PATCH")
    return set_error(ERR_NOT_IMPLEMENTED);

  // HTTP version check: we only support HTTP/1.0 and HTTP/1.1
  if (version != "HTTP/1.1" && version != "HTTP/1.0")
    return set_error(ERR_NOT_IMPLEMENTED);

  // URI must not be empty and must start with '/'
  if (raw_uri[0] != '/')
    return set_error(ERR_BAD_REQUEST);

  if(!parse_uri(raw_uri))
    return false;

  request.method = method;
  request.version = version;

  _state = PS_HEADERS;
  return true; // Continue to next state
}

bool HttpParser::parse_uri(std::string& raw_uri){

  std::string raw_path;

  size_t qmark = raw_uri.find('?');
  if (qmark == std::string::npos) {
    raw_path = raw_uri;
  } 
  else {
    raw_path = raw_uri.substr(0, qmark);
    request.query = raw_uri.substr(qmark + 1);
  }

  std::string decoded_path;
  if(!percent_decode(raw_path, decoded_path))
    return set_error(ERR_BAD_REQUEST);
  std::cout << "[DEBUG] Decoded path: " << decoded_path << std::endl;
  if(!normalize_path(decoded_path, request.path)){
      return set_error(ERR_BAD_REQUEST);
  }
  std::cout << "[DEBUG HTTP PARSER] Normalized path: " << request.path << std::endl;
  //exit(0); // For testing, exit after parsing the request line. In production, you would continue processing.
  return true;
}

// ────────────────────────────────────────────────────────────────────────
//  request Line (uri) helper functions
// ────────────────────────────────────────────────────────────────────────

//- Rejects any URI that is empty or does not begin with a leading '/'
//- Collapses consecutive slashes into a single slash (e.g., "//a///b//" -> "/a/b/")
//- Removes self-referential '.' segments while preserving directory context (e.g., "/a/./b" -> "/a/b", "/a/." -> "/a/").
//- Pops the previous directory segment when encountering a valid ".." (e.g., "/a/b/../c" -> "/a/c"). FALSE if ../ (root level)
//- Preserves trailing slash if the original URI ended with '/', '/.' or '/..' (e.g., "/a/b/.." -> "/a/")
//- Reduces an empty or fully-popped path to root ("/").
bool HttpParser::normalize_path(const std::string& src, std::string& dest)
{
    // Origin-form request target must begin with '/'
    if (src.empty() || src[0] != '/')
        return false;

    std::string out;
    std::string last;
    out.reserve(src.size());

    size_t pos = 0;

    while (pos < src.size()) {
      size_t end = src.find('/', pos);
      if (end == std::string::npos)
          end = src.size();

      std::string seg = src.substr(pos, end - pos);
      pos = end + 1;

      if (seg.empty())
          continue; // Collapses consecutive slashes like "//"

      last = seg;
      if (seg == "..")
      {
        if (out.empty())
            return false;             // If out is empty, we are at root (/..) and trying to step higher -> 400
        out.erase(out.rfind('/'));    // drop the previous "/segment", because /b/.. neutralilzes itself
      }
      else if (seg != "."){
        out.append("/");
        out.append(seg);
      }
    }

    bool is_dir = (src[src.size() - 1] == '/') || last == "." || last == "..";

    // Reconstruct final path
    if (out.empty()) {
      dest = "/";
    } 
    else {
      if (is_dir) {
          out.append("/");
      }
      dest = out;
    }
    return true;
}

bool HttpParser::percent_decode(const std::string &src, std::string &dest) 
{ 
  std::string result;
  result.reserve(src.size());

  for (size_t i = 0; i < src.size(); ++i) {
    if (src[i] == '%') {
        // Must have at least 2 characters left
      if (i + 2 >= src.size())
          return false;

      int hi = hex_val(src[i + 1]);
      int lo = hex_val(src[i + 2]);

      // Must be valid hexadecimal digits
      if (hi < 0 || lo < 0)
          return false;

      char byte = static_cast<char>((hi << 4) | lo);

      // Reject null-byte injection
      if (byte == '\0')
          return false;

      result += byte;
      i += 2;
    } else {
        // Leave '+' as a literal '+' for the URI path
        result += src[i];
    }
  }
  dest = result;
  return true;
}

// ────────────────────────────────────────────────────────────────────────
//  Header Parsing
// ────────────────────────────────────────────────────────────────────────
/*
** Reads header lines until "\r\n\r\n" is reached.
**
** Format of a header line: "key: Value\r\n"
**   - Key is normalized to lowercase (HTTP headers are case-insensitive)
**   - Value is trimmed
**   - Following lines with leading space/tab are appended to the previous header
**     (Header folding, RFC 7230 §3.2.6)
**
** After the headers: evaluate Content-Length or Transfer-Encoding
** to know what comes next.
*/
// All Keys will be lowercase.
// values will be trimmed of leading and trailing whitespace.
// Duplicate keys are not allowed. If a duplicate key is found, the request is rejected with
bool HttpParser::parse_headers()
{
  if (!headers_arrived())
    return false;

  while (true) {
    size_t crlf =  _input_buffer.find("\r\n"); //find newline
    if (crlf == std::string::npos)
        return set_error(ERR_BAD_REQUEST);
  
    std::string line = _input_buffer.substr(0, crlf);  //save line and erase it from _input_buffer at the same time

    // Empty line = end of headers.
    if (line.empty()) {
      //_input_buffer.erase(0, 4); //get rid of empty line in _input_buffer
      _input_buffer.erase(0, crlf + 2); // erase the \r\n of the blank line
      parse_cookies();
      _state = PS_HEADERS_COMPLETE;
      return true;
    }

    _input_buffer.erase(0, crlf + 2);  //erase leftover /r/n

    // Header must contain ':'.
    size_t colon = line.find(':');
    if (colon == std::string::npos || colon == 0)
        return set_error(ERR_BAD_REQUEST);

    // Whitespace before ':' is invalid.
    if (line[colon - 1] == ' ' ||
        line[colon - 1] == '\t')
        return set_error(ERR_BAD_REQUEST);

    // We don't support obsolete header folding. If line begins with ' ', reject it!
    if (line[0] == ' ' || line[0] == '\t')
        return set_error(ERR_BAD_REQUEST);

    std::string key = to_lower(line.substr(0, colon));
    if(!is_valid_key(key))
      return set_error(ERR_BAD_REQUEST);

    std::string value = trim(line.substr(colon + 1)); //Key can have whitespaces

    // Don't allow duplicate Content-Length. If I'm currently parsing a Content-Length header, and I have already seen a Content-Length header, reject the request
    if (key == "content-length" &&
        request.headers.find(key) != request.headers.end())
        return set_error(ERR_BAD_REQUEST);

    // Don't allow duplicate Transfer-Encoding.
    if (key == "transfer-encoding" &&
        request.headers.find(key) != request.headers.end())
        return set_error(ERR_BAD_REQUEST);

    if (key == "cookie" && request.headers.find(key) != request.headers.end())
        request.headers[key] += "; " + value;
    else
        request.headers[key] = value;
    }
}

void HttpParser::parse_cookies()
{
    std::map<std::string, std::string>::const_iterator it = request.headers.find("cookie");
    if (it == request.headers.end() || it->second.empty())
        return;

    const std::string& raw = it->second;
    size_t pos = 0;
    while (pos < raw.size())
    {
        size_t semi = raw.find(';', pos);
        if (semi == std::string::npos)
            semi = raw.size();
        std::string pair = trim(raw.substr(pos, semi - pos));
        size_t eq = pair.find('=');
        if (eq != std::string::npos && eq > 0)
        {
            std::string name = trim(pair.substr(0, eq));
            std::string val  = trim(pair.substr(eq + 1));
            if (!name.empty())
                request.cookies[name] = val;
        }
        pos = semi + 1;
    }
}

// wait for complete headers to arrive, Prevent too large headers
bool HttpParser::headers_arrived(){
  size_t header_end = _input_buffer.find("\r\n\r\n");

  if (header_end == std::string::npos){ //Could mean that more headers will arrive, or that empty line is missing
    //std::cout << "No rnrn in header block found" << std::endl;
    if (_input_buffer.size() > MAX_HEADER_SIZE){ // Therefore every byte currently in raw_ must be parsed as a header.
        return set_error(ERR_BAD_REQUEST);
    }
    return false; // Need more data.
  }
  else if (header_end + 4 > MAX_HEADER_SIZE)
    return set_error(ERR_BAD_REQUEST);
  //std::cout << "rnrn in header block found" << std::endl;
  return true;
}

//insure that the Host header is present and not empty, as required by HTTP/1.1
bool HttpParser::check_host(){
  
  if(request.headers.find("host") == request.headers.end())
    return set_error(ERR_BAD_REQUEST);

  std::map<std::string, std::string>::iterator host = request.headers.find("host");
  
  // Host exists but is empty.
  if (host != request.headers.end() && host->second.empty())
        return set_error(ERR_BAD_REQUEST);

  return true;
}

// ────────────────────────────────────────────────────────────────────────
//  Header Parsing Helper
// ────────────────────────────────────────────────────────────────────────

std::string HttpParser::validHostname(){

  std::map<std::string, std::string>::const_iterator it =
    request.headers.find("host");

  // No Host header
  if (it == request.headers.end())
      return "";

  // Host header exists but value is empty
  if (it->second.empty())
      return "";

  const std::string& host = it->second;
  size_t colon = host.find(':');

  if (colon == std::string::npos)
      return host;

  return host.substr(0, colon);
}

int HttpParser::hex_val(char c) 
{
  if (c >= '0' && c <= '9')
    return c - '0';
  if (c >= 'a' && c <= 'f')
    return c - 'a' + 10;
  if (c >= 'A' && c <= 'F')
    return c - 'A' + 10;
  return -1;
}

bool HttpParser::is_valid_key(const std::string& name)
{
  if (name.empty())
      return false;

  for (size_t i = 0; i < name.size(); ++i) {
    char c = name[i];

    bool valid =
        (c >= 'a' && c <= 'z') ||
        (c >= 'A' && c <= 'Z') ||
        (c >= '0' && c <= '9') ||
        c == '!' || c == '#' || c == '$' ||
        c == '%' || c == '&' || c == '\'' ||
        c == '*' || c == '+' || c == '-' ||
        c == '.' || c == '^' || c == '_' ||
        c == '`' || c == '|' || c == '~';

      if (!valid)
        return false;
    }

  return true;
}


// ────────────────────────────────────────────────────────────────────────
//  CHUNK OR CONTENT-LENGTH DECISION
// ────────────────────────────────────────────────────────────────────────

// Prefer Transfer-Encoding over Content-Length if both are present, but parse both!. If neither is present, treat as no body and clear the body.
bool HttpParser::chunked_or_length(){
    
	//find Transfer header
	std::map<std::string, std::string>::iterator te = request.headers.find("transfer-encoding");
	
	// find Content-Length
	std::map<std::string, std::string>::iterator cl = request.headers.find("content-length");
	
	if(te == request.headers.end() && cl == request.headers.end()){ // If Neither ContentLength nor Transfer encoding is given, proceed as if there is no body. 
		std::cout << "[DEBUG HTTP PARSER] No Body given. Parsing Complete" << std::endl;
		_state = PS_COMPLETE;
		return true;
	}
	
	// Parse content Length even if te is also found and content Length gets overriden
	if (cl != request.headers.end()) {
		const std::string& value = cl->second;
		
	    if (value.empty()){
			std::cout << "[DEBUG  HTTP PARSER] Content-Length is empty" << std::endl;
			return set_error(ERR_BAD_REQUEST);
	    }
		
	    size_t len = 0;
		
	    for (size_t i = 0; i < value.size(); ++i)
	    {
			if (value[i] < '0' || value[i] > '9'){
				std::cout << "[DEBUG  HTTP PARSER] Content-Length contains non-numeric characters" << std::endl;
				return set_error(ERR_BAD_REQUEST);
			}
			
			size_t digit = value[i] - '0';
			
			// Prevent size_t overflow / values above maxBodySize.
			if (len > _maxBodySize / 10 || (len == _maxBodySize / 10 && digit > _maxBodySize % 10)){
				std::cout << "[DEBUG  HTTP PARSER] Content-Length is too large. Max allowed: " << _maxBodySize << std::endl;
				return set_error(ERR_TOO_LARGE);
			}
			len = len * 10 + digit;
		}
		
		request.content_length = len;
		if (len == 0) {
			std::cout << "[DEBUG HTTP PARSER] Body of size 0. Parsing Complete " << std::endl;
			_state = PS_COMPLETE;
		} 
		else {
			std::cout << "[DEBUG HTTP PARSER] Body with Content Length: " << len << std::endl;
			_state = PS_BODY_CONTENT_LENGTH;
		}
	}
	
	//Overwrite the previos if transfer Encoding is found. Parse Transfer Encoding
	if (te != request.headers.end()) {
		
		if(te->second.empty())
		return set_error(ERR_BAD_REQUEST);
		
    	std::string encoding = to_lower(trim(te->second));
		
	    // Deliberately only support "chunked".
	    if (encoding != "chunked")
			return set_error(ERR_BAD_REQUEST);
		std::cout << "[DEBUG HTTP PARSER] Transfer Encoding Chunked" << std::endl;
		_state = PS_BODY_CHUNKED;
	}
	return true;
}

// ────────────────────────────────────────────────────────────────────────
//  Parse Body when ContentLength given
// ────────────────────────────────────────────────────────────────────────

bool HttpParser::parse_body_content_length()
{
	std::cout << "Max Body size check: " << _maxBodySize << std::endl;
	if (request.content_length > _maxBodySize) 
    return set_error(ERR_TOO_LARGE);// 413 Payload Too Large
  
  size_t needed = request.content_length - request.body.size();
  size_t to_take = std::min(_input_buffer.size(), needed);
  //std::cout << "Printing request.content_length " << request.content_length << std::endl;
  //std::cout << "Test whats left in _input_buffer: " << _input_buffer << std::endl;
  request.body.append(_input_buffer, 0, to_take);
  _input_buffer.erase(0, to_take);
  //std::cout << "Test whats was appendend to body: " << request.body << std::endl;
  if (request.body.size() == request.content_length){
    if (request.method == "GET") //dont store the body
      request.body.clear();
    _state = PS_COMPLETE;
    return true;
  }

  // Still waiting for the client socket to deliver more bytes
  return false;
}

// ────────────────────────────────────────────────────────────────────────
//  Parse Transfer Encoding
// ────────────────────────────────────────────────────────────────────────
// Body: "5;ext=foo\r\nHello\r\n0;last=true\r\n\r\n"
  
bool HttpParser::parse_body_chunked(int fd)
{
    static size_t s_chunk_log_counter = 0;
    size_t offset = 0;

    std::cout << "[CHUNK ENTER] fd=" << fd
              << " parser=" << this
              << " buf=" << _input_buffer.size()
              << " offset=" << offset
              << " rem=" << _bytes_remaining
              << " zero=" << _chunked_zero_seen
              << " body=" << request.body.size()
              << " max=" << _maxBodySize << std::endl;

    while (true)
    {
        if (_chunked_zero_seen)
        {
            if (_input_buffer.size() - offset < 2)
            {
                std::cout << "[CHUNK WAIT_FINAL_CRLF] fd=" << fd
                          << " parser=" << this
                          << " avail=" << (_input_buffer.size() - offset) << std::endl;
                _input_buffer.erase(0, offset);
                return false;
            }
            if (_input_buffer.compare(offset, 2, "\r\n") != 0)
            {
                std::cout << "[CHUNK BAD_FINAL_CRLF] fd=" << fd
                          << " parser=" << this
                          << " buf=" << _input_buffer.size()
                          << " offset=" << offset << std::endl;
                _input_buffer.erase(0, offset);
                return set_error(ERR_BAD_REQUEST);
            }
            _input_buffer.erase(0, offset + 2);
            _state = PS_COMPLETE;
            std::cout << "[DEBUG HTTP PARSER] Completed parsing the chunked Body on fd: " << fd
                      << " total_body=" << request.body.size() << std::endl;
            return true;
        }

        if (_bytes_remaining == 0)
        {
            size_t pos = _input_buffer.find("\r\n", offset);
            if (pos == std::string::npos)
            {
                std::cout << "[CHUNK WAIT_SIZE] fd=" << fd
                          << " parser=" << this
                          << " buf=" << _input_buffer.size()
                          << " offset=" << offset << std::endl;
                _input_buffer.erase(0, offset);
                return false;
            }

            std::string chunkSize = _input_buffer.substr(offset, pos - offset);

            size_t ext_pos = chunkSize.find(';');
            if (ext_pos != std::string::npos)
                chunkSize = chunkSize.substr(0, ext_pos);

            size_t end = chunkSize.find_last_not_of(" \t");
            if (end == std::string::npos)
            {
                std::cout << "[CHUNK ERR] fd=" << fd << " reason=empty_hex" << std::endl;
                _input_buffer.erase(0, offset);
                return set_error(ERR_BAD_REQUEST);
            }
            chunkSize = chunkSize.substr(0, end + 1);

            std::stringstream ss;
            ss << std::hex << chunkSize;
            ss >> _bytes_remaining;

            if (ss.fail() || !ss.eof())
            {
                std::cout << "[CHUNK ERR] fd=" << fd << " reason=bad_hex raw=[" << chunkSize << "]" << std::endl;
                _input_buffer.erase(0, offset);
                return set_error(ERR_BAD_REQUEST);
            }

            if (++s_chunk_log_counter % 200 == 0 || _bytes_remaining == 0)
            {
                std::cout << "[CHUNK SIZE] fd=" << fd
                          << " parser=" << this
                          << " raw_hex=[" << chunkSize << "]"
                          << " rem=" << _bytes_remaining
                          << " body=" << request.body.size()
                          << " max=" << _maxBodySize << std::endl;
            }

            offset = pos + 2;

            if (_bytes_remaining == 0)
            {
                _chunked_zero_seen = true;
                continue;
            }

            if (_bytes_remaining > _maxBodySize ||
                request.body.size() + _bytes_remaining > _maxBodySize)
            {
                std::cout << "[CHUNK ERR] fd=" << fd
                          << " reason=too_large rem=" << _bytes_remaining
                          << " body=" << request.body.size()
                          << " max=" << _maxBodySize << std::endl;
                _input_buffer.erase(0, offset);
                return set_error(ERR_TOO_LARGE);
            }
        }

        if (_input_buffer.size() - offset < _bytes_remaining + 2)
        {
            _input_buffer.erase(0, offset);
            return false;
        }

        if (_input_buffer.compare(offset + _bytes_remaining, 2, "\r\n") != 0)
        {
            std::cout << "[CHUNK ERR] fd=" << fd
                      << " reason=missing_chunk_crlf rem=" << _bytes_remaining
                      << " body=" << request.body.size() << std::endl;
            _input_buffer.erase(0, offset);
            return set_error(ERR_BAD_REQUEST);
        }

        request.body.append(_input_buffer, offset, _bytes_remaining);
        offset += _bytes_remaining + 2;
        _bytes_remaining = 0;
    }
}
//   while (true)
//   {
//     // Step 1: Parse the chunk-size line n;
//     if (_chunk_bytes_remaining == 0)
//     {
//       size_t pos = _input_buffer.find("\r\n");
//       if (pos == std::string::npos)
//         return false; // false meaning keep on receiving data because chunk is not complete

//       std::string chunk = _input_buffer.substr(0, pos);

//       // Strip chunk extensions (e.g., "1a;ext=foo")
//       size_t ext_pos = chunk.find(';');
//       if (ext_pos != std::string::npos)
//         chunk = chunk.substr(0, ext_pos);

//       if (chunk.empty())
//         return set_error(ERR_BAD_REQUEST);

//       size_t chunk_len = 0;
//       for (size_t i = 0; i < chunk.size(); ++i)
//       {
//         int digit = hex_val(chunk[i]);
//         if (digit < 0)
//           return set_error(ERR_BAD_REQUEST);

//         size_t udigit = static_cast<size_t>(digit);
//         if (chunk_len > (static_cast<size_t>(-1) - udigit) / 16)
//           return set_error(ERR_TOO_LARGE);

//         chunk_len = chunk_len * 16 + udigit;
//       }

//       // 0-size chunk = end of body (require full "0...\r\n\r\n" before erasing)
//       if (chunk_len == 0)
//       {
//         if (_input_buffer.size() < pos + 4)
//           return false;

//         if (_input_buffer.compare(pos + 2, 2, "\r\n") != 0)
//           return set_error(ERR_BAD_REQUEST);

//         _input_buffer.erase(0, pos + 4);
//         _state = PS_COMPLETE;
// 		std::cout << "[DEBUG HTTP PARSER] Completed parsing the chunked Body " << std::endl;
//         return true;
//       }

//       if (chunk_len > _maxBodySize ||
//           request.body.size() + chunk_len > _maxBodySize)
//         return set_error(ERR_TOO_LARGE); // 413 Payload Too Large

//       _chunk_bytes_remaining = chunk_len;
//       _input_buffer.erase(0, pos + 2);
//     }

//     // Step 2: Consume chunk data + trailing "\r\n"
//     if (_input_buffer.size() < _chunk_bytes_remaining + 2)
//       return false;

//     if (_input_buffer.compare(_chunk_bytes_remaining, 2, "\r\n") != 0)
//       return set_error(ERR_BAD_REQUEST);

//     request.body.append(_input_buffer, 0, _chunk_bytes_remaining);
//     _input_buffer.erase(0, _chunk_bytes_remaining + 2);
//     _chunk_bytes_remaining = 0;
//   }
//}


//useful helper for http request 

void HttpParser::parseKeepAlive(bool& keep_alive, const std::map<std::string, std::string>& headers){

    std::map<std::string, std::string>::const_iterator it = headers.find("connection");
    if (it != headers.end()) {
        if (it->second == "keep-alive") {
            keep_alive = true;
        } else if (it->second == "close") {
            keep_alive = false;
        }
    }
    else
        keep_alive = true; // Default to keep-alive if not specified
}

//Setter and getter
// HttpRequest& HttpParser::request(){
//    return request; 
// }

void HttpParser::setMaxBodySize(size_t size) {
    _maxBodySize = size;
}

const std::string& HttpParser::InputBuffer() const{
   return _input_buffer;
}

bool HttpParser::set_error(ParseError err)
{
  _error = err;
  _state = PS_ERROR;
  return false;
}

int HttpParser::errorCodeParser() const{
  return static_cast<int>(_error); 
}

const ParseState& HttpParser::parseState() const {
  return _state;
}

void HttpParser::reset() {
  _state = PS_REQUEST_LINE;
  _error = ERR_NONE;
  _chunked_zero_seen = false;
  _maxBodySize = 0;
  _bytes_remaining = 0;
  _chunk_bytes_remaining = 0;
  request.clear();
  //do not reset _input_buffer!
}

void HttpRequest::clear() { 
  method.clear();
  path.clear();
  query.clear();
  version.clear();
  headers.clear();
  cookies.clear();
  body.clear();
  content_type.clear();
  content_length = 0;
}

std::string HttpRequest::getCookie(const std::string& name) const {
  std::map<std::string, std::string>::const_iterator it = cookies.find(name);
  if (it != cookies.end())
    return it->second;
  return "";
}



// ════════════════════════════════════════════════════════════════════════
//
//   TESTING
//
// ════════════════════════════════════════════════════════════════════════

void HttpParser::print_result()
{   
    std::cout << "\n========== Print Parsed HTTP Request ==========\n";

    if (_state == PS_ERROR){
        std::cout << "State: ERROR\n";
        std::cout << "============================\n";
        return;
    }
    if (_state == PS_HEADERS)
        std::cout << "State: PS_HEADERS\n";
    else if (_state == PS_COMPLETE)
        std::cout << "State: COMPLETE\n";
    else if (_state == PS_BODY_CONTENT_LENGTH)
        std::cout << "State: BODY_CONTENT_LENGTH\n";
    else if (_state == PS_BODY_CHUNKED)
        std::cout << "State: BODY_CHUNKED\n";

    std::cout << "Method: " << request.method << std::endl;
    std::cout << "Version: " << request.version << std::endl;
    std::cout << "Path: " << request.path << std::endl;
    std::cout << "Query: " << request.query << std::endl;


    std::cout << "\nHeaders:\n";

    for (std::map<std::string, std::string>::iterator it =
             request.headers.begin();
         it != request.headers.end();
         ++it)
    {
        std::cout << "[" << it->first << "] = ["
                  << it->second << "]\n";
    }

    std::cout << "Content-Length: "
              << request.content_length << "\n";

    // std::cout << "Body: "
    //         << request.body << "\n";

    //std::cout << "============================\n";
}

// ════════════════════════════════════════════════════════════════════════
//
//   HttpParser — Implementation
//
// ════════════════════════════════════════════════════════════════════════


HttpRequest::HttpRequest() {
    clear();
}

HttpParser::HttpParser() :
_state(PS_REQUEST_LINE), 
_error(ERR_NONE),
_bytes_remaining(0),
_chunked_zero_seen(false),
_chunk_bytes_remaining(0),
_maxBodySize(0)     // overridden while parsing from server Block
{}       

HttpParser::~HttpParser() {
}

HttpParser::HttpParser(const HttpParser &src)
  : 
    request(src.request),
    _state(src._state),
    _error(src._error),
    _input_buffer(src._input_buffer),
    _bytes_remaining(src._bytes_remaining),
    _chunked_zero_seen(src._chunked_zero_seen),
   // _chunk_bytes_remaining(src._chunk_bytes_remaining)
    _maxBodySize(src._maxBodySize)
{}

HttpParser &HttpParser::operator=(const HttpParser &src) {
  if (this != &src) {
    _state  = src._state;
    _error  = src._error;
    request = src.request;
    _input_buffer    = src._input_buffer;
    _bytes_remaining = src._bytes_remaining;
    _chunked_zero_seen = src._chunked_zero_seen;
    _chunk_bytes_remaining = src._chunk_bytes_remaining;
    _maxBodySize = src._maxBodySize;
  }
  return *this;
}
