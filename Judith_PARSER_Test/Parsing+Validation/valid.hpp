#ifndef VALID_HPP
#define VALID_HPP

#include <iostream>
#include <string>
#include <map>
#include <cctype>
#include <vector>
#include <sstream>


#define MAX_HEADER_SIZE 8192


///// Test

struct LocationBlock {
    std::string path;                   // e.g. "/cgi-bin", "/uploads", "/"
    std::string root;                   // e.g. "/var/www/html"
    std::vector<std::string> methods;   // e.g. ["GET", "POST"]
    std::string index;                  // e.g. "index.html"
    bool autoindex;                     // true / false
    std::string cgiPath;                // e.g. "/usr/bin/python3" (empty if non-CGI)
    std::string redirect;               // return / rewrite directive if applicable
    size_t clientMaxBodySize;
};

// 2. Represents a single `server { ... }` block == 1 website and its filesstem
struct ServerBlock {
  int             port;                               // e.g. 8080
  size_t  	      max_body_size;
  std::string     host;                   // Listening Socket IP address for bind()
  std::string     root;                   // Default root if location doesn't specify one
  
  std::vector<std::string> domains;       // DomainNames. The NGINX specification allows domains to take any number of space-separated arguments: e.g. ["localhost", "example.com"]. Storing them in a std::vector<std::string> ensures your parser can accept multiple names per line without syntax errors.
  std::map<int, std::string> errorPages;  // 404 -> "/errors/404.html"
  std::vector<LocationBlock> locations; //stores individual location{} blocks of the server{} block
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

  //public so client can call
  bool chunked_or_length();
  
  HttpRequest _req;
  size_t max_body_size;
  const HttpRequest &request() const;

  std::string get_raw(){ return _raw;};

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