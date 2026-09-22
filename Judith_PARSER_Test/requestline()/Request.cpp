#include "request.hpp"

// int hex_val(char c);
// bool percent_decode(const std::string &src, std::string &dest);
// void normalize_path(const std::string& src, std::string& dest);


bool HttpParser::set_error(ParseError err)
{
  _error = err;
  _state = PS_ERROR;
  return false;
}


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

bool HttpParser::parse_request_line() 
{
  size_t crlf = _raw.find("\r\n");
  if (crlf == std::string::npos) 
  {
    if (_raw.size() > MAX_HEADER_SIZE)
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

  if(!parse_uri(raw_uri))
    return false;

  _req.method = method;
  _req.version = version;

  _state = PS_HEADERS;
  return true; // Continue to next state
}