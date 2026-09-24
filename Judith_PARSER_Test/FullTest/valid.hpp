#ifndef VALID_HPP
#define VALID_HPP


#include <iostream>
#include <string>
#include <map>
#include <cctype>
#include <vector>
#include <sstream>
#define MAX_HEADER_SIZE 8192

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

  enum ResourceType {
    RES_STATIC_FILE,
    RES_CGI_SCRIPT,
    RES_DIRECTORY,
    RES_HANDLED_OR_ERROR // A response (redirect, 404, 405, 403) was already queued
  };

struct HttpRequest {

  HttpRequest() {     // Definition needs to be moved
    clear();
  }

  std::string method;
  std::string path;
  std::string query; 
  std::string version;
  std::string targetPath;
  int statusCode;
  std::string reason;

  std::map<std::string, std::string> headers;
  std::string body;
  size_t content_length;      //(J) brauche eventuell Noch Content Type Header
  std::string content_type;
  
  static bool routing();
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

  //Constructor
  HttpParser();
  HttpParser(int n); //n for testing
  HttpParser(const HttpParser &src);
  HttpParser &operator=(const HttpParser &src);
  ~HttpParser();

  //for testing
  void print_result();

  //main logic
  void feed(const char *data, size_t len);
  void reset();
  void process();


  //_state Control
  bool is_complete() const;
  bool is_idle() const; 
  bool is_incomplete() const;
  int error_code() const;
  ParseState get_state();
  bool has_error() const;
  //void set_state();

  //public so client can call
  bool chunked_or_length();
  std::string get_hostname();
  
  HttpRequest   _req;                     //public for now
  size_t        max_body_size;
  std::string   get_raw(){ return _raw;};
  
  //const HttpRequest &request() const;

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








#endif