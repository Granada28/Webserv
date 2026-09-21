

#ifndef HTTPPARSER_HPP
#define HTTPPARSER_HPP

#include <iostream>
#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <map>
#include <sstream>
#include <string>

//for testing
#include <unistd.h>
#include <sys/socket.h>
//


#define MAX_EVENTS 64
#define BACKLOG 10
#define RECV_BUF 4096
#define TIMEOUT_MS 30000
#define MAX_HEADER_SIZE 8192
#define MAX_BODY_SIZE 1048576

#include "Client.hpp"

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
  std::string content_type;
  HttpRequest() : content_length(0) {}
};


//In production servers (like NGINX) and projects like 42 webserv, the parser processes one request at a time.
//The parser retains leftover unparsed bytes in its internal buffer (_raw), but it stops advancing once the current request is complete (PS_COMPLETE).
class HttpParser {
public:
  // HttpParser();
  // HttpParser(const HttpParser &src);
  // HttpParser &operator=(const HttpParser &src);
  // ~HttpParser();

  void recv_ClientSocket(Client& cli);
  void reset();

  bool is_complete() const;
  bool is_idle() const; 
  bool is_incomplete() const;
  bool has_error() const;
  int _errorcode() const;
  ParseState state();
  void feed(const char *data, size_t len);

  // Output inspection
  const HttpRequest &request() const;

private:
  ParseState  _state;
  ParseError  _error;
  HttpRequest _req;
  std::string _raw;
  size_t bytes_remaining_;

  void process();
  bool parse_request_line();
  bool parse_headers();
  bool parse_body_content_length();
  bool parse_body_chunked();
  bool set_error(ParseError err);

  // Prevent accidental slicing/deep copies if not implemented
  HttpParser(const HttpParser&);
  HttpParser& operator=(const HttpParser&);
};

#endif // HTTPPARSER_HPP