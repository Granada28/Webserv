#include "HttpParser.hpp"


bool HttpParser::is_idle() const {      //Hanging on state Request line with no bytes in parser buffer _raw
  return _state == PS_REQUEST_LINE && _raw.empty();
}

bool HttpParser::is_incomplete() const {
  return !is_idle();
}

ParseState HttpParser::state(){
    return _state;
}

bool HttpParser::has_error() const 
{ 
  return _state == PS_ERROR; 
}

// Return 0 on success, or HTTP 400 on syntax error
int parse_and_syntax_check(const char *data, size_t len, HttpRequest &req, size_t &header_bytes_consumed) {
  std::string raw(data, len);

  // 1. Locate the end of the HTTP headers (\r\n\r\n)
  size_t header_end = raw.find("\r\n\r\n");
  if (header_end == std::string::npos)
    return -1; // Incomplete: need to read more data from the socket

  header_bytes_consumed = header_end + 4;
  std::string header_block = raw.substr(0, header_end);

  // 2. Extract and parse the Request-Line
  size_t first_crlf = header_block.find("\r\n");
  std::string request_line = (first_crlf == std::string::npos) ? header_block : header_block.substr(0, first_crlf);

  // Request-Line must contain exactly two single space separators: METHOD SP TARGET SP VERSION
  size_t sp1 = request_line.find(' ');
  if (sp1 == std::string::npos) return 400;
  size_t sp2 = request_line.find(' ', sp1 + 1);
  if (sp2 == std::string::npos) return 400;
  if (request_line.find(' ', sp2 + 1) != std::string::npos) return 400; // Extra spaces

  req.method = request_line.substr(0, sp1);
  std::string target = request_line.substr(sp1 + 1, sp2 - (sp1 + 1));
  req.version = request_line.substr(sp2 + 1);

  // Validate method token characters (RFC 7230: uppercase token)
  for (size_t i = 0; i < req.method.size(); ++i) {
    if (!std::isupper(static_cast<unsigned char>(req.method[i])))
      return 400;
  }

  // Parse URI target
  if (!parse_uri(target, req.uri))
    return 400;

  // 3. Parse and syntax-check Headers
  size_t offset = (first_crlf == std::string::npos) ? header_block.size() : first_crlf + 2;

  while (offset < header_block.size()) {
    size_t next_crlf = header_block.find("\r\n", offset);
    if (next_crlf == std::string::npos)
      next_crlf = header_block.size();

    std::string line = header_block.substr(offset, next_crlf - offset);
    offset = next_crlf + 2;

    if (line.empty())
      continue;

    // RFC 7230 §3.2.4: Reject obs-fold (lines beginning with space or tab)
    if (line[0] == ' ' || line[0] == '\t')
      return 400;

    size_t colon = line.find(':');
    if (colon == std::string::npos || colon == 0)
      return 400;

    // RFC 7230 §3.2.4: No whitespace allowed immediately before colon (e.g., "Host : ...")
    if (line[colon - 1] == ' ' || line[colon - 1] == '\t')
      return 400;

    std::string field_name = line.substr(0, colon);
    // Validate field-name characters
    for (size_t i = 0; i < field_name.size(); ++i) {
      char c = field_name[i];
      if (std::isspace(static_cast<unsigned char>(c)) || c == ':' || c < 33 || c > 126)
        return 400;
    }

    std::string key = to_lower_str(field_name);
    std::string value = trim_spaces(line.substr(colon + 1));

    // Combine duplicate header values with commas (RFC 7230 §3.2.2)
    if (req.headers.count(key)) {
      req.headers[key] += ", " + value;
    } else {
      req.headers[key] = value;
    }
  }

  return 0; // Syntax parse successful
}