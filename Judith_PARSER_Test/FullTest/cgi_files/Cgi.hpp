#ifndef CGI_HPP
#define CGI_HPP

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


struct Client;
struct HttpRequest;

int test_waitpid(Client& cli); //for testing

struct CgiResponse
{
    int cgi_statusCode;
    std::string cgi_statusMessage;
    std::map<std::string, std::string> cgi_headers;
    std::string cgi_body;
};

struct HttpResponse
{
    int statusCode;
    std::string statusMessage;
    std::map<std::string, std::string> headers;
    std::string body;
};

struct CgiState
{
    pid_t       pid;
    int         parent_out;
    int         parent_in;

    std::string body_to_write;
    size_t      bytes_written;

    timespec    start_time;
    bool        is_active;

    std::string script_path;
    std::string interpreter_path;

    std::string raw_output;
    CgiResponse cgi_response;

    CgiState() : pid(-1), parent_out(-1), parent_in(-1), bytes_written(0), is_active(false), script_path(""), interpreter_path(""){}

    void reset();

};

class CgiHandler
{
public:
  static int execCgi(CgiState& _cgi, Client& client);
  //static void epollSetup(Client& client);
  static bool parseCgiOutput(Client& cli);
  static bool isValidCgiOutput(std::string& cgi_output, CgiResponse& cgi_response, Client& cli);
  
private:
  CgiHandler();

// CGI Output parsing&validation. Need to be public because called from within readCGI
  static bool parseHeaderBlock(CgiResponse& cgi_response, const std::string& HeaderBlock);
  static bool getValidStatus(CgiResponse& cgi_response, const std::string& value);
  static bool isValidContentType(const std::string& ct);
  static bool isValidKey(const std::string& key);
  static bool isValidLocation(const std::string& location);

  //Cgi Setup
  static char** buildArgv (const Client& client);
  static char** envMapToChar(const std::map<std::string, std::string>& envMap );
  static std::map<std::string, std::string> buildEnv(const HttpRequest& req, const Client& cli);
    // static HttpResponse toHttpResponse(
    //     const CgiResponse& response
    // );
};

#endif