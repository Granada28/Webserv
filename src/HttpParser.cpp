
#include "HttpParser.hpp"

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
static std::string percent_decode(const std::string &s) 
{
  std::string result;
  result.reserve(s.size());
  for (size_t i = 0; i < s.size(); ++i) {
    if (s[i] == '%' && i + 2 < s.size()) {
      int hi = hex_val(s[i + 1]);
      int lo = hex_val(s[i + 2]);
      if (hi >= 0 && lo >= 0) {
        result += static_cast<char>(hi * 16 + lo);
        i += 2;
        continue;
      }
    } else if (s[i] == '+') {
      result += ' '; // In query strings, '+' means a space
      continue;
    }
    result += s[i];
  }
  return result;
}

/*
** Parses the query string into a key→value map.
**   "q=hello&page=2&flag" → { "q":"hello", "page":"2", "flag":"" }
*/
static void parse_query_string(const std::string &raw, std::map<std::string, std::string> &out) 
{
  std::istringstream ss(raw);
  std::string token;
  while (std::getline(ss, token, '&')) {
    if (token.empty())
      continue;
    size_t eq = token.find('=');
    if (eq == std::string::npos) {
      out[percent_decode(token)] = ""; // Flag without value
    } else {
      std::string key = percent_decode(token.substr(0, eq));
      std::string val = percent_decode(token.substr(eq + 1));
      out[key] = val;
    }
  }
}

/*
** Splits a URI string into path and query string.
**   "/search?q=hello" → path="/search", raw_query="q=hello"
*/
static Uri parse_uri(const std::string &raw_uri) 
{
  Uri uri;
  size_t qmark = raw_uri.find('?');
  if (qmark == std::string::npos) {
    uri.path = percent_decode(raw_uri);
  } else {
    uri.path = percent_decode(raw_uri.substr(0, qmark));
    uri.raw_query = raw_uri.substr(qmark + 1);
    parse_query_string(uri.raw_query, uri.query);
  }
  // Fragment (#...) is never sent by the browser → ignore
  return uri;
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

HttpParser::HttpParser() : state_(PS_REQUEST_LINE), error_(ERR_NONE), bytes_remaining_(0) {}


HttpParser::HttpParser(const HttpParser &src) 
  : state_(src.state_), error_(src.error_), raw_(src.raw_), 
    req_(src.req_), bytes_remaining_(src.bytes_remaining_)
{
  
}

HttpParser &HttpParser::operator=(const HttpParser &src)
{
  if (this == &src)
    return *this;
  this->state_ = src.state_;
  this->error_ = src.error_;
  this->raw_ = src.raw_;
  this->req_ = src.req_;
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

void HttpParser::feed(const char *data, size_t len) 
{
  if (state_ == PS_COMPLETE || state_ == PS_ERROR)
    return;
  raw_.append(data, len);
  process();
}

int HttpParser::error_code() const 
{ 
    return static_cast<int>(error_); 
}

const HttpRequest &HttpParser::request() const 
{ 
    return req_; 
}

// ── Main processing loop ──────────────────────────────────────────
/*
** Called every time new bytes arrive.
** The while(true) loop runs through the state machine until
** either the request is complete, an error occurs,
** or more data is needed (break).
*/
void HttpParser::process() 
{
  while (true) {
    switch (state_) {
    case PS_REQUEST_LINE:
      if (!parse_request_line())
        return;
      break;
    case PS_HEADERS:
      if (!parse_headers())
        return;
      break;
    case PS_BODY_CONTENT_LENGTH:
      if (!parse_body_content_length())
        return;
      break;
    case PS_BODY_CHUNKED:
      if (!parse_body_chunked())
        return;
      break;
    case PS_COMPLETE:
    case PS_ERROR:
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
    // Not yet complete → wait for more data
    if (raw_.size() > MAX_HEADER_SIZE)
      return set_error(ERR_BAD_REQUEST); // Line too long
    return false;
  }

  std::string line = raw_.substr(0, crlf);
  raw_.erase(0, crlf + 2); // Remove processed bytes from buffer

  std::istringstream ss(line);
  std::string method, raw_uri, version;
  if (!(ss >> method >> raw_uri >> version))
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
  if (raw_uri.empty() || raw_uri[0] != '/')
    return set_error(ERR_BAD_REQUEST);

  req_.method = method;
  req_.uri = parse_uri(raw_uri);
  req_.version = version;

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
          req_.headers.find("transfer-encoding");
      std::map<std::string, std::string>::iterator cl =
          req_.headers.find("content-length");

      if (te != req_.headers.end() &&
          te->second.find("chunked") != std::string::npos) {
        state_ = PS_BODY_CHUNKED;
      } else if (cl != req_.headers.end()) {
        // Parse Content-Length safely with strtol
        char *endptr;
        long len = std::strtol(cl->second.c_str(), &endptr, 10);
        if (len < 0 || *endptr != '\0')
          return set_error(ERR_BAD_REQUEST); // Invalid Content-Length
        req_.content_length = static_cast<size_t>(len);
        if (req_.content_length > MAX_BODY_SIZE)
          return set_error(ERR_TOO_LARGE);
        if (req_.content_length == 0) {
          state_ = PS_COMPLETE; // No body
        } else {
          bytes_remaining_ = req_.content_length;
          state_ = PS_BODY_CONTENT_LENGTH;
        }
      } else {
        state_ = PS_COMPLETE; // No body expected
      }
      return true; // Next step
    }

    // Header folding: line starts with space/tab
    // → append to the last header ("obs-fold", RFC 7230)
    if ((line[0] == ' ' || line[0] == '\t') && !req_.headers.empty()) {
      std::map<std::string, std::string>::iterator last = req_.headers.end();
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
        req_.headers.find(key);
    if (existing != req_.headers.end())
      existing->second += ", " + value;
    else
      req_.headers[key] = value;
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
    req_.body = raw_.substr(0, bytes_remaining_);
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
        req_.body.size() > MAX_BODY_SIZE - chunk_size)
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
    req_.body += raw_.substr(crlf + 2, chunk_size);
    raw_.erase(0, total_needed); // Remove chunk completely
  }
}

// ── Set error ────────────────────────────────────────────────────────
bool HttpParser::set_error(ParseError err)
{
  error_ = err;
  state_ = PS_ERROR;
  return false;
}
