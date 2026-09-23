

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
//#define MAX_BODY_SIZE 1048576 //not fit subject requirement

enum ParseError {
  ERR_NONE = 0,
  ERR_BAD_REQUEST = 400,
  ERR_TOO_LARGE = 413,
  ERR_NOT_IMPLEMENTED = 501
};

enum ParseState {
  PS_REQUEST_LINE,
  PS_HEADERS,
  PS_HEADERS_COMPLETE,
  PS_BODY_CONTENT_LENGTH,
  PS_BODY_CHUNKED,
  PS_COMPLETE,
  PS_ERROR
};

struct HttpRequest {
  
  enum ResourceType {
    RES_STATIC_FILE,
    RES_CGI_SCRIPT,
    RES_DIRECTORY,
    RES_HANDLED_OR_ERROR // A response (redirect, 404, 405, 403) was already queued
  };

  HttpRequest() {     // Definition needs to be moved
    clear();
  }

  std::string method;
  std::string path;
  std::string query; 
  std::string version;
  std::string targetPath;

  std::map<std::string, std::string> headers;
  std::string body;
  size_t content_length;      //(J) brauche eventuell Noch Content Type Header
  std::string content_type;
  
  static bool routing();
  static bool resolvepath();
  ResourceType _type;

  void clear() {      // Definition needs to be moved. Used when parsing Http Request
    method.clear();
    path.clear();
    query.clear();
    version.clear();
    headers.clear();
    body.clear();
    content_type.clear();
    content_length = 0;
  }
};


class HttpParser {
public:
  HttpParser(std::string& raw);
  HttpParser(const HttpParser &src);
  HttpParser &operator=(const HttpParser &src);
  ~HttpParser();

  void feed(const char *data, size_t len);
  void reset();
  void process();

  bool is_complete() const;
  bool is_idle() const; 
  bool is_incomplete() const;
  int error_code() const;
  bool has_error() const;
  ParseState get_state();

  //public so client can call
  bool chunked_or_length();
  std::string get_hostname();
  
  HttpRequest   _req;                     //public for now
  size_t        max_body_size;
  std::string get_raw(){ return _raw;};
  
  //const HttpRequest &request() const;

private:
  ParseState  _state;
  ParseError  _error;
  std::string _raw;
  size_t _bytes_remaining;
  int   _n; //for testing

  bool set_error(ParseError err);

  //requestline
  bool parse_request_line();
  bool parse_uri(std::string& raw_uri);
  static bool percent_decode(const std::string &src, std::string &dest);
  static void normalize_path(const std::string& src, std::string& dest);
    

  //parse headers
  bool parse_headers();
  bool headers_arrived();
  bool check_host();
  bool chunked_or_length();
  static bool is_valid_key(const std::string& key);
  static int hex_val(char c);

  //body
  bool parse_body_content_length();
  bool parse_body_chunked();
};

#endif // HTTPPARSER_HPP