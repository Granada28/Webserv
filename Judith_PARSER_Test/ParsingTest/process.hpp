
#include <iostream>
#include <string>
#include <map>
#include <cctype>
#include <vector>
#include <sstream>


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
  PS_HEADERS_COMPLETE,
  PS_BODY_CONTENT_LENGTH,
  PS_BODY_CHUNKED,
  PS_COMPLETE,
  PS_ERROR
};

struct HttpRequest {
  std::string method;
  std::string path;
  std::string query; 
  std::string version;

  std::map<std::string, std::string> headers;
  std::string body;
  size_t content_length;      //(J) brauche eventuell Noch Content Type Header
  std::string content_type;
  
  HttpRequest() {     // Definition needs to be moved
    clear();
  }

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
  HttpParser(int n); //n for testing
  HttpParser(const HttpParser &src);
  HttpParser &operator=(const HttpParser &src);
  ~HttpParser();

  //for testing
  void print_result();

  void feed(const char *data, size_t len);
  void reset();
  void process();

  bool is_complete() const;
  bool is_idle() const; 
  bool is_incomplete() const;
  int error_code() const;
  ParseState get_state();
  const HttpRequest &request() const;
  HttpRequest _req;

  bool chunked_or_length();
private:
  ParseState  _state;
  ParseError  _error;
  std::string _raw;
  size_t _bytes_remaining;
  
  //for testing
  int   _n; 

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
  static bool is_valid_key(const std::string& key);
  static int hex_val(char c);


  //body
  bool parse_body_content_length();
  bool parse_body_chunked();
};

