
#ifndef CGI_HPP
#define CGI_HPP

#include <string>
#include <map>
#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <sstream>
#include <iostream>
#include <cstring>
#include <fcntl.h>
#include <unistd.h>
#include <sys/types.h>

// HttpParser.hpp defines HttpRequest and HttpResponse (stub).
// Client.hpp defines Client struct and CgiState.
// Config.hpp defines LocationBlock, ServerBlock.
// NOTE: cgi.hpp must NOT include Judith_ConfigParsing_Idee.hpp (not valid C++).
#include "HttpParser.hpp"
#include "Client.hpp"

//Here starts CGI handler code
class CgiHandler {
public:
  // Only public interface your server event loop needs to call
  static bool isCgiRequest(const std::string& uri);
  static bool startProcess(const HttpRequest& req, const Client& client);
  static bool validateCgiFiles(std::string& fullpath, const Client& client);
  static void handleCgiWrite(Client& cli);  // called when parent_out is EPOLLOUT-ready
  static void handleCgiRead(Client& cli);   // called when parent_in  is EPOLLIN-ready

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
  static char**       buildArgv(const std::string& scriptPath, const std::string& interpreterPath);
  static char**       envMapToChar(const std::map<std::string, std::string>& envMap);

  // CGI Read-Write functions
  static std::string  readCgiOutput(int fd);
  
  // CGI Output parsing & validation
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
