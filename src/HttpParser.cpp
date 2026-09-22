
#include "../include/Server.hpp"



// ────────────────────────────────────────────────────────────────────────
//  String-helper functions (file-local)
// ────────────────────────────────────────────────────────────────────────

// Converts a string to lowercase (for case-insensitive header keys)
static std::string to_lower(std::string s) 
{
  std::transform(s.begin(), s.end(), s.begin(), ::tolower);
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

//Takes whatever raw bytes just arrived from the network.
//Appends them directly to an internal unread buffer (raw_)
//Immediately invokes process()
void HttpParser::feed(const char* buf, size_t bytesread) {
  if (_state == PS_ERROR) 
    return;
  _raw.append(buf, bytesread);
  process(); // parse one request at a time
}


void HttpParser::process() 
{
  std::cout << "Inside Process" << std::endl;
  while (true) {
    switch (_state) {
    case PS_REQUEST_LINE:
    {
      std::cout << "Inside PS_REQUEST_LINE" << std::endl;
      if (!parse_request_line()) //Searches for the first \r\n
        return; //error or not enough bytes have arrived yet, wait for new epolltrigger to call recv again
      else
      {
        _state = PS_HEADERS; //can proceed
        break;
      }
    }
    case PS_HEADERS:
    {
      std::cout << "Inside PS_HEADERS" << std::endl;
      if (!parse_headers()) //Searches for \r\n\r\n
        return; // error or not enough bytes have arrived yet,
      break; // _state either content length or chunked now
    }
    case PS_BODY_CONTENT_LENGTH:
      if (!parse_body_content_length())
        return;
      break; //_state should be COMPLETE
    case PS_BODY_CHUNKED:
      if (!parse_body_chunked())
        return;
      break; //_state should be COMPLETE
    case PS_COMPLETE:
    case PS_ERROR: //should be covered already by returning false from previous functionss
      return;
    }
  }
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
  size_t crlf = _raw.find("\r\n");
  if (crlf == std::string::npos) 
  {
    if (_raw.size() > MAX_HEADER_SIZE)
        return set_error(ERR_BAD_REQUEST); // Line too long
    return false;// Not yet complete → wait for more data
  }

  std::cout << "End of Requestline found" << std::endl;


  std::string line = _raw.substr(0, crlf);
  _raw.erase(0, crlf + 2); // Remove processed bytes from buffer

  if (line.empty())
        return true; // Ignore leading blank line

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

  _req.method = method;
  _req.version = version;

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
    _req.query = raw_uri.substr(qmark + 1);
  }

  std::string decoded_path;
  if(!percent_decode(raw_path, decoded_path))
    return false;

  normalize_path(decoded_path, _req.path);

  return true;
}

// ────────────────────────────────────────────────────────────────────────
//  request Line (uri) helper functions
// ────────────────────────────────────────────────────────────────────────

void HttpParser::normalize_path(const std::string& src, std::string& dest)
{
    std::vector<std::string> segments;
    size_t start = 0;
    bool ends_with_slash = false;

    // Check if the original path intended a directory via trailing slash, '.', or '..'
    if (!src.empty() && src[src.size() - 1] == '/')
        ends_with_slash = true;

    while (start < src.size()) {
        while (start < src.size() && src[start] == '/')
            start++;
        if (start >= src.size())
            break;

        size_t end = src.find('/', start);
        if (end == std::string::npos)
            end = src.size();

        std::string seg = src.substr(start, end - start);

        if (seg == "..") {
            if (!segments.empty())
                segments.pop_back();
            ends_with_slash = true; // '/a/b/..' refers to a directory
        } else if (seg == ".") {
            ends_with_slash = true; // '/a/.' refers to a directory
        } else {
            segments.push_back(seg);
            ends_with_slash = false;
        }
        start = end;
    }

    // Use a local string to guarantee 100% alias safety (normalize_path(p, p))
    std::string result;
    for (size_t i = 0; i < segments.size(); ++i) {
        result += "/" + segments[i];
    }

    if (result.empty()) {
        result = "/";
    } else if (ends_with_slash && result[result.size() - 1] != '/') {
        result += "/";
    }

    dest = result;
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
** Format of a header line: "Key: Value\r\n"
**   - Key is normalized to lowercase (HTTP headers are case-insensitive)
**   - Value is trimmed
**   - Following lines with leading space/tab are appended to the previous header
**     (Header folding, RFC 7230 §3.2.6)
**
** After the headers: evaluate Content-Length or Transfer-Encoding
** to know what comes next.
*/
bool HttpParser::parse_headers()
{
  if (!headers_arrived())
    return false;

  while (true) {
    size_t crlf =  _raw.find("\r\n"); //find newline
    if (crlf == std::string::npos)
        return set_error(ERR_BAD_REQUEST);
  
    std::string line = _raw.substr(0, crlf);  //save line and erase it from _raw

    // Empty line = end of headers.
    if (line.empty()) {

      _raw.erase(0, 4); //get rid of empty line in _raw

      if(!check_host())
        return false;

      if(!chunked_or_length())
        return false;
        
      return true;
    }

    _raw.erase(0, crlf + 2);  //erase leftover /r/n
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
      return set_error(ERR_BAD_REQUEST)

    std::string value = trim(line.substr(colon + 1)); //Key can have whitespaces

    // Don't allow duplicate Content-Length. If I'm currently parsing a Content-Length header, and I have already seen a Content-Length header, reject the request
    if (key == "content-length" &&
        _req.headers.find(key) != _req.headers.end())
        return set_error(ERR_BAD_REQUEST);

    // Don't allow duplicate Transfer-Encoding.
    if (key == "transfer-encoding" &&
        _req.headers.find(key) != _req.headers.end())
        return set_error(ERR_BAD_REQUEST);

    _req.headers[key] = value;
    }
}

// wait for complete headers to arrive, Prevent too large headers
bool HttpParser::headers_arrived(){
  size_t header_end = _raw.find("\r\n\r\n");

  if (header_end == std::string::npos){ //Could mean that more headers will arrive, or that empty line is missing
    std::cout << "No rnrn in header block found" << std::endl;
    if (_raw.size() > MAX_HEADER_SIZE){ // Therefore every byte currently in raw_ must be parsed as a header.
        return set_error(ERR_BAD_REQUEST);
    }
    return false; // Need more data.
  }
  else if (header_end + 4 > MAX_HEADER_SIZE)
    return set_error(ERR_BAD_REQUEST);
  std::cout << "rnrn in header block found" << std::endl;
  return true;
}

bool HttpParser::check_host(){
  
  if(_req.headers.find("host") == _req.headers.end())
    return set_error(ERR_BAD_REQUEST);

  std::map<std::string, std::string>::iterator host = _req.headers.find("host");
  
  // Host exists but is empty.
  if (host != _req.headers.end() && host->second.empty())
        return set_error(ERR_BAD_REQUEST);

  return true;
}


bool HttpParser::chunked_or_length(){
    
  //find Transfer header
  std::map<std::string, std::string>::iterator te = _req.headers.find("transfer-encoding");

  // find Content-Length
  std::map<std::string, std::string>::iterator cl = _req.headers.find("content-length");

  if(te == _req.headers.end() && cl == _req.headers.end()){ // If Neither ContentLength nor Transfer encoding is given, proceed as if there is no body. 
    _state = PS_COMPLETE;
    return true;
  }

  //parse content Length
  if (cl != _req.headers.end()) {
    const std::string& value = cl->second;

    if (value.empty())
        return set_error(ERR_BAD_REQUEST);

    size_t len = 0;

    for (size_t i = 0; i < value.size(); ++i) {
        if (value[i] < '0' || value[i] > '9')
            return set_error(ERR_BAD_REQUEST);

        size_t digit = value[i] - '0';

        // Prevent size_t overflow / values above MAX_BODY_SIZE.
        if (len > MAX_BODY_SIZE / 10 || (len == MAX_BODY_SIZE / 10 
            && digit > MAX_BODY_SIZE % 10))
            return set_error(ERR_BAD_REQUEST);

        len = len * 10 + digit;
    }
    _req.content_length = len;
    if (len == 0) {
        _state = PS_COMPLETE;
    } 
    else {
        //bytes_remaining_ = len;     //to decide
        _state = PS_BODY_CONTENT_LENGTH;
    }
  }

  //Overwrite the previos if transfer Encoding is found. Parse Transfer Encoding
  if (te != _req.headers.end()) {

    if(te->second.empty())
        return set_error(ERR_BAD_REQUEST);

    std::string encoding = to_lower(trim(te->second));

    // Deliberately only support "chunked".
    if (encoding != "chunked")
        return set_error(ERR_BAD_REQUEST);

    _state = PS_BODY_CHUNKED;
  }
  return true;
}

// ────────────────────────────────────────────────────────────────────────
//  Header Parsing Helper
// ────────────────────────────────────────────────────────────────────────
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
//  state checks
// ────────────────────────────────────────────────────────────────────────

bool HttpParser::is_idle() const {      //Hanging on state Request line with no bytes in parser buffer _raw //only need for error checking maybde
  return _state == PS_REQUEST_LINE && _raw.empty();
}

bool HttpParser::is_incomplete() const {
  return !is_idle();
}

ParseState HttpParser::state(){
    return _state;
}

// ── Set error ────────────────────────────────────────────────────────
bool HttpParser::set_error(ParseError err)
{
  _error = err;
  _state = PS_ERROR;
  return false;
}


/* (HttpParser::headers_arrived()
Suppose the client sends:
Host: example.com\r\n
Content-Length: 100000\r\n      //There is no: \r\n\r\n

Then suppose the next recv() gives you:
\r\n
[100000 bytes body]

*/


// ── State: BODY_CONTENT_LENGTH ───────────────────────────────────────────
/*
** Reads exactly content_length bytes as body.
** Can arrive distributed over multiple recv() calls.
*/// ────────────────────────────────────────────────────────────────────────
//  Parse Body when ContentLength given
// ────────────────────────────────────────────────────────────────────────

bool HttpParser::parse_body_content_length()
{
  size_t needed = _req.content_length - _req.body.size();
  size_t to_take = std::min(_raw.size(), needed);
  std::cout << "Printing _req.content_length " << _req.content_length << std::endl;
  std::cout << "Test whats left in _raw: " << _raw << std::endl;
  _req.body.append(_raw, 0, to_take);
  _raw.erase(0, to_take);
  std::cout << "Test whats was appendend to body: " << _req.body << std::endl;
  if (_req.body.size() == _req.content_length)
  {
      _state = PS_COMPLETE;
      return true;
  }

  // Still waiting for the client socket to deliver more bytes
  return false;
}

// ────────────────────────────────────────────────────────────────────────
//  Parse Transfer Encoding
// ────────────────────────────────────────────────────────────────────────

bool HttpParser::parse_body_chunked()
{
    // No current chunk -> read chunk size
    if (_bytes_remaining == 0)
    {
        size_t pos = _raw.find("\r\n");

        if (pos == std::string::npos)
            return false;

        std::string size_str = _raw.substr(0, pos);

        std::stringstream ss;
        ss << std::hex << size_str;
        ss >> _bytes_remaining;

        if (ss.fail())
        {
            _state = PS_ERROR;
            return false;
        }

        _raw.erase(0, pos + 2);

        // 0-size chunk = end of body
        if (_bytes_remaining == 0)
        {
            if (_raw.size() < 2)
                return false;

            if (_raw.compare(0, 2, "\r\n") != 0)
            {
                _state = PS_ERROR;
                return false;
            }

            _raw.erase(0, 2);

            _state = PS_COMPLETE;
            return true;
        }
    }

    // We know how many bytes belong to this chunk.
    if (_raw.size() < _bytes_remaining + 2)
        return false;

    _req.body.append(_raw, 0, _bytes_remaining);

    // Chunk data must end with CRLF
    if (_raw.compare(_bytes_remaining, 2, "\r\n") != 0)
    {
        _state = PS_ERROR;
        return false;
    }

    _raw.erase(0, _bytes_remaining + 2);

    _bytes_remaining = 0;

    return true;
}
// ── State: BODY_CHUNKED ──────────────────────────────────────────────────
/*
** Chunked transfer encoding (RFC 7230 §4.1):
**
** A chunk consists of:
**   <hex-size>\r\n
**   <data>\r\n
**
** The last chunk has size 0:
**   0\r\n
**   \r\n
**
** We read chunk-by-chunk and build the body together.
*/ 
//MAX VERSION:
// bool HttpParser::parse_body_chunked() 
// {
//   while (true) {
//     // Read chunk size line
//     size_t crlf = _raw.find("\r\n");
//     if (crlf == std::string::npos)
//       return false; // Wait

//     std::string size_line = _raw.substr(0, crlf);

//     // Ignore chunk extensions (e.g. "a ; name=value")
//     size_t semi = size_line.find(';');
//     if (semi != std::string::npos)
//       size_line = size_line.substr(0, semi);

//     // Parse hex size
//     size_t chunk_size = 0;
//     std::istringstream hex_ss(trim(size_line));
//     if (!(hex_ss >> std::hex >> chunk_size))
//       return set_error(ERR_BAD_REQUEST);

//     // Check for integer overflow in body size calculation
//     if (chunk_size > MAX_BODY_SIZE || 
//         _req.body.size() > MAX_BODY_SIZE - chunk_size)
//       return set_error(ERR_TOO_LARGE);

//     // Last chunk (size 0) → end of body
//     if (chunk_size == 0) {
//       _raw.erase(0, crlf + 2); // Remove "0\r\n"
//       // Skip trailer headers until "\r\n\r\n" or "\r\n"
//       size_t end = _raw.find("\r\n");
//       if (end != std::string::npos)
//         _raw.erase(0, end + 2);
//       _state = PS_COMPLETE;
//       return true;
//     }

//     // Check if the entire chunk + "\r\n" is already in the buffer
//     // Prevent overflow: check components separately
//     if (chunk_size > _raw.size() || 
//         crlf + 4 > _raw.size() ||
//         crlf + 4 + chunk_size > _raw.size())
//       return false; // Wait
//     size_t total_needed = crlf + 2 + chunk_size + 2;

//     // Append chunk data to body
//     _req.body += _raw.substr(crlf + 2, chunk_size);
//     _raw.erase(0, total_needed); // Remove chunk completely
//   }
// }





// ════════════════════════════════════════════════════════════════════════
//
//   HttpParser — Implementation
//
// ════════════════════════════════════════════════════════════════════════

HttpParser::HttpParser(std::string& raw)
  : __raw(raw),
    _state(PS_REQUEST_LINE), // 1st declared
    _error(ERR_NONE),        // 2nd declared
    _bytes_remaining(0)      // 5th declared
{
}


HttpParser::HttpParser(const HttpParser &src)
  : _state(src._state),
    _error(src._error),
    _req(src._req),
    _raw(src._raw),
    _bytes_remaining(src._bytes_remaining)
{
}

HttpParser &HttpParser::operator=(const HttpParser &src) {
  if (this != &src) {
    _state = src._state;
    _error = src._error;
    _req = src._req;
    _raw = src._raw;
    _bytes_remaining = src._bytes_remaining;
  }
  return *this;
}

HttpParser::~HttpParser() {}


void HttpParser::reset() {
  _state = PS_REQUEST_LINE;
  _error = ERR_NONE;
  _req = _req.clear();
  //do not reset _raw!
  _bytes_remaining_ = 0;
}

bool HttpParser::is_complete() const 
{ 
  return _state == PS_COMPLETE; 
}

bool HttpParser::has_error() const 
{ 
  return _state == PS_ERROR; 
}



int HttpParser::_errorcode() const 
{ 
    return static_cast<int>(_error); 
}

const HttpRequest &HttpParser::request() const 
{ 
    return _req; 
}
