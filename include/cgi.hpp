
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

struct CgiResponse{
    int cgi_statusCode;
    std::string cgi_statusMessage;
    std::map<std::string, std::string> cgi_headers;
    std::string cgi_body;
  };


//Here starts my code


//these functions do not belong in my cgi Class. They are general for parsing, validating, routing
const LocationBlock*  findMatchingLocation(const ServerBlock& server, const std::string& uriPath);
std::string           getroot(const LocationBlock& loc, const ServerBlock& srv);
bool                  checkextension(const std::string& path, const std::string& ext);


class CgiHandler {
public:
  // Only public interface your server event loop needs to call
  static void runCGI(Client& cliient);
  static int  validateCgiFiles(Client& client);
  static bool isCgiRequest(const std::string& uri);

  // Public CGI Read-Write functions called if epoll triggers
  static void readCgi(Client& cli);
  static void writeCgi(Client& cli);

private:
  CgiHandler(); //inhibit instantiation

  // CGI Output parsing&validation. Need to be public because called from within readCGI
  static bool parseCgiOutput(Client& cli);
  static bool parseHeaderBlock(CgiResponse& cgi_response, const std::string& HeaderBlock);
  static bool getValidStatus(CgiResponse& cgi_response, const std::string& value);
  static bool isValidContentType(const std::string& ct);
  static bool isValidKey(const std::string& key);
  static bool isValidCgiOutput(std::string& cgi_output, CgiResponse& cgi_response);

  // CGI Request Validation
  static bool isValidLocation(const std::string& location);

  // CGI Child functions called from execCGI()
  static int      execCgi(Client& client);
  static void     epollSetupCGI(Client& cli);
  static std::map<std::string, std::string> buildEnv(const HttpRequest& req, const Client& cli);
  static char**   buildArgv(const Client& cli);
  static char**   envMapToChar(const std::map<std::string, std::string>& envMap);

  // CGI to HTTP
  static HttpResponse CgiToHttpResponse(const CgiResponse& cgi_response);
};


#endif


///////////////////////

