
#include "header.hpp"




bool HttpParser::set_error(ParseError err)
{
  _error = err;
  _state = PS_ERROR;
  return false;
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




// ════════════════════════════════════════════════════════════════════════
//
//   HttpParser — Implementation
//
// ════════════════════════════════════════════════════════════════════════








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
// Transfer-Encoding takes precedence over Content-Length.
// But i still need to parse and validate a Content length too, if it exists! So do that first and overwrite with transfer if needed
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

bool HttpParser::check_host(){
  
  if(_req.headers.find("host") == _req.headers.end())
    return set_error(ERR_BAD_REQUEST);

  std::map<std::string, std::string>::iterator host = _req.headers.find("host");
  
  // Host exists but is empty.
  if (host != _req.headers.end() && host->second.empty())
        return set_error(ERR_BAD_REQUEST);

  return true;
}


bool HttpParser::is_valid_key(const std::string& name)
{
  if (name.empty())
      return set_error(ERR_BAD_REQUEST);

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
        return set_error(ERR_BAD_REQUEST);
    }

  return true;
}

/*
Suppose the client sends:
Host: example.com\r\n
Content-Length: 100000\r\n      //There is no: \r\n\r\n

Then suppose the next recv() gives you:
\r\n
[100000 bytes body]

*/
// wait for complete headers to arrive
// Prevent too large headers
bool HttpParser::headers_arrived(){
  size_t header_end = _raw.find("\r\n\r\n");

  if (header_end == std::string::npos){ //Could mean that more headers will arrive, or that empty line is missing 
    if (_raw.size() > MAX_HEADER_SIZE){ // Therefore every byte currently in raw_ must be parsed as a header.
        return set_error(ERR_BAD_REQUEST);
    }
    return false; // Need more data.
  }
  else if (header_end + 4 > MAX_HEADER_SIZE)
        return set_error(ERR_BAD_REQUEST);
  return true;
}


bool HttpParser::parse_headers()
{
  if (!headers_arrived())
    return false;

  while (true) {
    size_t crlf =  _raw.find("\r\n"); //find newline
    if (crlf == std::string::npos)
        return set_error(ERR_BAD_REQUEST);

    std::string line = _raw.substr(0, crlf);  //save line and erase it from _raw
    _raw.erase(0, crlf + 2);

    // Empty line = end of headers.
    if (line.empty()) {

      if(!check_host())
        return false;

      if(!chunked_or_length())
        return false;
        
      return true;
    }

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
      return false;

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

