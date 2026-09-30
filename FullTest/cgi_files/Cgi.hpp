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
#include <sys/wait.h>
#include <stdio.h>

#include <ctime>

class Client;
struct HttpRequest;

//int test_waitpid(Client& cli); //for testing


struct CgiResponse
{
    int cgi_statusCode;
    std::string cgi_statusMessage;
    std::map<std::string, std::string> cgi_headers;
    std::string cgi_body;
};

struct CgiProcess
{
    pid_t       pid;
    int         cgi_stdin;
    int         cgi_stdout;


    const char* body_to_write; 
    size_t      total_bytes_written;
    size_t      bytes_left;
    //CgiEnum     state;
    time_t      start_time;
    bool        is_active;
    bool        error;
    bool        pipe_closed;


    std::string script_path;
    std::string interpreter_path;

    std::string raw_output;
    CgiResponse cgi_response;

    CgiProcess() : pid(-1), cgi_stdin(-1), cgi_stdout(-1), total_bytes_written(0), is_active(false), error(false), script_path(""), interpreter_path(""){}

    void reset();

};

class CgiHandler
{
  public:
    static bool execCgi(CgiProcess& _cgi, Client& client);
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
    static char** buildArgv (const CgiProcess& cgi);
    static char** envMapToChar(const std::map<std::string, std::string>& envMap );
    static std::map<std::string, std::string> buildEnv(const Client& cli);
      // static HttpResponse toHttpResponse(
      //     const CgiResponse& response
      // );
};

#endif