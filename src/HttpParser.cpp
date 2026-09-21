
#include "../include/Server.hpp"



// ────────────────────────────────────────────────────────────────────────
//  New Addition to Parsing Logic
// ────────────────────────────────────────────────────────────────────────

bool HttpParser::is_idle() const {      //Hanging on state Request line with no bytes in parser buffer _raw
  return _state == PS_REQUEST_LINE && _raw.empty();
}

bool HttpParser::is_incomplete() const {
  return !is_idle();
}

ParseState HttpParser::state(){
    return _state;
}



// ────────────────────────────────────────────────────────────────────────
//  URI-helper functions (file-local)
// ────────────────────────────────────────────────────────────────────────

/*
** Helper function: converts a hex character to its int value.
** Needed for percent-decoding (%2F → '/')
*/
static int hex_val(char c) 
{
  if (c >= '0' && c <= '9')
    return c - '0';
  if (c >= 'a' && c <= 'f')
    return c - 'a' + 10;
  if (c >= 'A' && c <= 'F')
    return c - 'A' + 10;
  return -1;
}

/*
** Percent-decoding: converts URL-encoded characters back.
**   "%20" → " ",  "%2F" → "/",  "+" → " "
*/
static bool percent_decode(const std::string &src, std::string &dest) 
{ 
  std::string result;
  result.reserve(src.size());

  for (size_t i = 0; i < src.size(); ++i) {
    if (s[i] == '%') {
        // Must have at least 2 characters left
      if (i + 2 >= s.size())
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

//normalize_path should never return false if the input is a valid string beginning with "/"
static void normalize_path(const std::string& src, std::string& dest)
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


/*
** Splits a URI string into path and query string.
**   "/search?q=hello" → path="/search", raw_query="q=hello"
*/
static bool HttpParser::parse_uri(std::string& raw_uri)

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
  if(!percent_decode(raw_path, decoded_path)){
    return false;

  normalizePath(decoded_path, _req.path);

  return true;
}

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

// ════════════════════════════════════════════════════════════════════════
//
//   HttpParser — Implementation
//
// ════════════════════════════════════════════════════════════════════════

HttpParser::HttpParser() : state_(PS_REQUEST_LINE), _error(ERR_NONE), bytes_remaining_(0) {}


HttpParser::HttpParser(const HttpParser &src) 
  : state_(src.state_), _error(src._error), raw_(src.raw_), 
    _req(src._req), bytes_remaining_(src.bytes_remaining_)
{
  
}

HttpParser &HttpParser::operator=(const HttpParser &src)
{
  if (this == &src)
    return *this;
  this->state_ = src.state_;
  this->_error = src._error;
  this->raw_ = src.raw_;
  this->_req = src._req;
  this->bytes_remaining_ = src.bytes_remaining_;
  return *this;
}

HttpParser::~HttpParser() {}

bool HttpParser::is_complete() const 
{ 
  return state_ == PS_COMPLETE; 
}

bool HttpParser::has_error() const 
{ 
  return state_ == PS_ERROR; 
}



int HttpParser::_errorcode() const 
{ 
    return static_cast<int>(_error); 
}

const HttpRequest &HttpParser::request() const 
{ 
    return _req; 
}


//Takes whatever raw bytes just arrived from the network.
//Appends them directly to an internal unread buffer (raw_)
//Immediately invokes process()
void HttpParser::feed(const char* buf, size_t bytesread) {
  if (_state == PS_ERROR) 
    return;
  _raw.append(buf, bytesread);
  process(); // parse one request at a time
}

// ── Main processing loop ──────────────────────────────────────────
/*
** If a parsing function returns false (not enough bytes yet) or the state becomes PS_ERROR, it exits the loop and returns control back to the network layer.
** If a request finishes, it pushes the completed request into a ready queue, resets internal parser state back to PS_REQUEST_LINE, and loops again immediately to check if bytes from a next request are already in raw_
** Called every time new bytes arrive.
** The while(true) loop runs through the state machine until
** either the request is complete, an error occurs,
** or more data is needed (break).
*/
//NEW to fit epolleventloop:

void HttpParser::process() 
{
  while (true) {
    switch (_state) {
    case PS_REQUEST_LINE:
    {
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

// ── State: REQUEST_LINE ──────────────────────────────────────────────────
/*
** Reads the first line: "METHOD URI HTTP/VERSION\r\n"
** Validates method and HTTP version.
** Splits the URI into path + query string.
*/
bool HttpParser::parse_request_line() 
{
  size_t crlf = raw_.find("\r\n");
  if (crlf == std::string::npos) 
  {
    if (raw_.size() > MAX_HEADER_SIZE)
        return set_error(ERR_BAD_REQUEST); // Line too long
    return false;// Not yet complete → wait for more data
  }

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

  if(!parse_uri(raw_uri);

  _req.method = method;
  _req.version = version;

  state_ = PS_HEADERS;
  return true; // Continue to next state
}

// ── State: HEADERS ───────────────────────────────────────────────────────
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
  while (true) {
    size_t crlf = raw_.find("\r\n");
    if (crlf == std::string::npos) {
      if (raw_.size() > MAX_HEADER_SIZE)
        return set_error(ERR_BAD_REQUEST);
      return false; // Wait for more data
    }

    std::string line = raw_.substr(0, crlf);
    raw_.erase(0, crlf + 2);

    // Empty line "\r\n" = end of headers
    if (line.empty()) {
      // Determine body: Transfer-Encoding takes precedence over Content-Length
      // (RFC 7230 §3.3.3)
      std::map<std::string, std::string>::iterator te =
          _req.headers.find("transfer-encoding");
      std::map<std::string, std::string>::iterator cl =
          _req.headers.find("content-length");

      if (te != _req.headers.end() &&
          te->second.find("chunked") != std::string::npos) {
        state_ = PS_BODY_CHUNKED;
      } else if (cl != _req.headers.end()) {
        // Parse Content-Length safely with strtol
        char *endptr;
        long len = std::strtol(cl->second.c_str(), &endptr, 10);
        if (len < 0 || *endptr != '\0')
          return set_error(ERR_BAD_REQUEST); // Invalid Content-Length
        _req.content_length = static_cast<size_t>(len);
        if (_req.content_length > MAX_BODY_SIZE)
          return set_error(ERR_TOO_LARGE);
        if (_req.content_length == 0) {
          state_ = PS_COMPLETE; // No body
        } else {
          bytes_remaining_ = _req.content_length;
          state_ = PS_BODY_CONTENT_LENGTH;
        }
      } else {
        state_ = PS_COMPLETE; // No body expected
      }
      return true; // Next step
    }

    // Header folding: line starts with space/tab
    // → append to the last header ("obs-fold", RFC 7230)
    if ((line[0] == ' ' || line[0] == '\t') && !_req.headers.empty()) {
      std::map<std::string, std::string>::iterator last = _req.headers.end();
      --last;
      last->second += " " + trim(line);
      continue;
    }

    // Normal header: "Key: Value"
    size_t colon = line.find(':');
    if (colon == std::string::npos || colon == 0)
      return set_error(ERR_BAD_REQUEST); // Colon missing or key empty

    std::string key = to_lower(trim(line.substr(0, colon)));
    std::string value = trim(line.substr(colon + 1));

    // Duplicate headers: combine values comma-separated (RFC 7230 §3.2.2)
    std::map<std::string, std::string>::iterator existing =
        _req.headers.find(key);
    if (existing != _req.headers.end())
      existing->second += ", " + value;
    else
      _req.headers[key] = value;
  }
}

// ── State: BODY_CONTENT_LENGTH ───────────────────────────────────────────
/*
** Reads exactly content_length bytes as body.
** Can arrive distributed over multiple recv() calls.
*/
bool HttpParser::parse_body_content_length() 
{
  if (raw_.size() >= bytes_remaining_) {
    // All body bytes have arrived
    _req.body = raw_.substr(0, bytes_remaining_);
    raw_.erase(0, bytes_remaining_);
    bytes_remaining_ = 0;
    state_ = PS_COMPLETE;
    return true;
  }
  // Not enough data yet → wait
  return false;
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
bool HttpParser::parse_body_chunked() 
{
  while (true) {
    // Read chunk size line
    size_t crlf = raw_.find("\r\n");
    if (crlf == std::string::npos)
      return false; // Wait

    std::string size_line = raw_.substr(0, crlf);

    // Ignore chunk extensions (e.g. "a ; name=value")
    size_t semi = size_line.find(';');
    if (semi != std::string::npos)
      size_line = size_line.substr(0, semi);

    // Parse hex size
    size_t chunk_size = 0;
    std::istringstream hex_ss(trim(size_line));
    if (!(hex_ss >> std::hex >> chunk_size))
      return set_error(ERR_BAD_REQUEST);

    // Check for integer overflow in body size calculation
    if (chunk_size > MAX_BODY_SIZE || 
        _req.body.size() > MAX_BODY_SIZE - chunk_size)
      return set_error(ERR_TOO_LARGE);

    // Last chunk (size 0) → end of body
    if (chunk_size == 0) {
      raw_.erase(0, crlf + 2); // Remove "0\r\n"
      // Skip trailer headers until "\r\n\r\n" or "\r\n"
      size_t end = raw_.find("\r\n");
      if (end != std::string::npos)
        raw_.erase(0, end + 2);
      state_ = PS_COMPLETE;
      return true;
    }

    // Check if the entire chunk + "\r\n" is already in the buffer
    // Prevent overflow: check components separately
    if (chunk_size > raw_.size() || 
        crlf + 4 > raw_.size() ||
        crlf + 4 + chunk_size > raw_.size())
      return false; // Wait
    size_t total_needed = crlf + 2 + chunk_size + 2;

    // Append chunk data to body
    _req.body += raw_.substr(crlf + 2, chunk_size);
    raw_.erase(0, total_needed); // Remove chunk completely
  }
}

// ── Set error ────────────────────────────────────────────────────────
bool HttpParser::set_error(ParseError err)
{
  _error = err;
  state_ = PS_ERROR;
  return false;
}
