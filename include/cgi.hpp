
/////////////////////////////////////////////////


#ifndef CGI_HPP
#define CGI_HPP

#include <string>
#include <map>

//#....

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <map>
#include <sstream>
#include <string>

# include <iostream>
# include <cstring>
# include <fcntl.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/uio.h>

#include "Client.hpp"
#include "Judith_ConfigParsing_Idee.hpp"
#include "HttpParser.hpp"

struct HttpResponse{
  int statusCode;
  std::string statusMessage;
  std::map<std::string, std::string> headers;
  std::string body;
};

typedef union epoll_data {
    void    *ptr; //Because epoll_data is a union, you must choose one: either use data.fd or use data.ptr. You cannot store both simultaneously.
    int      fd;
    uint32_t u32;
    uint64_t u64;
} epoll_data_t;

struct epoll_event {
    uint32_t     events; /* Epoll events bitmask (EPOLLIN, EPOLLOUT, etc.) */
    epoll_data_t data;   /* User data variable (a union) */
};


//Here starts my code
class CgiHandler {
public:
  // Only public interface your server event loop needs to call
  static bool isCgiRequest(const std::string& uri);
  static bool startProcess(const HttpRequest& req, const Client& client);
  static bool validateCgiFiles(std::string& fullpath, const Client& client);

private:
  CgiHandler(); //inhibit instantiation

  struct CgiResponse {
    int statusCode;
    std::string statusMessage;
    std::map<std::string, std::string> headers;
    std::string body;

    CgiResponse() : statusCode(0), statusMessage("") {}
  };

  // CGI Request Validation
  static bool isValidLocation(const std::string& location);

  // CGI Child functions
  static std::map<std::string, std::string> buildEnv(const HttpRequest& req);
  static char**       buildArgv();
  static char** env   envMapToChar(const std::map<std::string, std::string>& envMap);

  // CGI Read-Write functions
  static std::string  readCgiOutput(int fd);
  
  // CGI Output parsing&validation
  static bool parseCgiOutput(const std::string& raw, CgiResponse& cgi_response);
  static bool parseHeaderBlock(const std::string& block, CgiResponse& cgi_response);
  static bool isValidStatus(const std::string& val, CgiResponse& cgi_response);
  static bool isValidContentType(const std::string& ct);
  static bool isValidKey(const std::string& key);
  static bool isValidCgiOutput(std::string& cgi_output, CgiResponse& cgi_response);

  // CGI to HTTP
  static HttpResponse CgiToHttpResponse(const CgiResponse& cgi_response);
};


#endif


///////////////////////

