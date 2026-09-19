

#ifndef HTTPPARSER_HPP
#define HTTPPARSER_HPP

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <map>
#include <sstream>
#include <string>

#define MAX_EVENTS 64
#define BACKLOG 10
#define RECV_BUF 4096
#define TIMEOUT_MS 30000
#define MAX_HEADER_SIZE 8192
#define MAX_BODY_SIZE 1048576

enum ParseError {
  ERR_NONE = 0,
  ERR_BAD_REQUEST = 400,
  ERR_TOO_LARGE = 413,
  ERR_NOT_IMPLEMENTED = 501
};

enum ParseState {
  PS_REQUEST_LINE,
  PS_HEADERS,
  PS_BODY_CONTENT_LENGTH,
  PS_BODY_CHUNKED,
  PS_COMPLETE,
  PS_ERROR
};

struct Uri {
  std::string path;
  std::string raw_query;
  std::map<std::string, std::string> query;
};

struct HttpRequest {
  std::string method;
  Uri uri;
  std::string version;

  std::map<std::string, std::string> headers;
  std::string body;
  size_t content_length;      //(J) brauche eventuell Noch Content Type Header
  HttpRequest() : content_length(0) {}
};

// ── HttpResponse stub ─────────────────────────────────────────────────────
// Minimal definition so Client.hpp compiles.
// Dev 3 (HTTP & CGI Master) will expand this struct with full response logic.
struct HttpResponse {
  int                                status_code;   // e.g. 200, 404
  std::string                        status_text;   // e.g. "OK", "Not Found"
  std::map<std::string, std::string> headers;
  std::string                        body;

  HttpResponse() : status_code(0) {}
};


class HttpParser {
public:
  HttpParser();
  HttpParser(const HttpParser &src);
  HttpParser &operator=(const HttpParser &src);
  ~HttpParser();

  void feed(const char *data, size_t len);

  bool is_complete() const;
  bool has_error() const;
  int error_code() const;

  const HttpRequest &request() const;

private:
  ParseState state_;
  ParseError error_;
  std::string raw_; 
  HttpRequest req_;
  size_t bytes_remaining_;

  void process();

  bool parse_request_line();
  bool parse_headers();
  bool parse_body_content_length();
  bool parse_body_chunked();
  bool set_error(ParseError err);
};

#endif // HTTPPARSER_HPP