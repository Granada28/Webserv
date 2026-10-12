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

#define MAX_CGI_OUTPUT 1048576 // 1 MB
#define CGI_CLIENT_TIMEOUT_SEC 5 // 5 seconds


//int test_waitpid(Client& cli); //for testing
enum CgiState
{
    CGI_NOT_STARTED,
    CGI_RUNNING,
    CGI_COMPLETE,
    CGI_ERROR
};

struct CgiResponse
{
    CgiResponse() : cgi_statusCode(0), cgi_statusMessage(""), cgi_headers(), cgi_body("") {}
    int                                 cgi_statusCode;
    std::string                         cgi_statusMessage;
    std::map<std::string, std::string>  cgi_headers;
    bool                                cgi_keep_alive;
    std::string                         cgi_body;
    std::string                         raw_headers; // Raw output from the CGI script, including headers and body
};

struct CgiProcess
{
    pid_t       pid;
    int         cgi_stdin;
    int         cgi_stdout;
    CgiState    state;
    bool        eof_reached;   // Set to true when read() == 0
    bool        child_exited;  // Set to true when waitpid() > 0
    int         exit_status;   // Stores status from waitpid

    size_t      total_bytes_written; //to childs  stdin
    size_t      total_bytes_read; //from child stdout
    time_t      start_time;
    bool        pipe_closed;


    std::string script_path;
    std::string interpreter_path;
    std::map<std::string, std::string> env;

    std::string raw_output;
    CgiResponse cgi_response;

 
    CgiProcess(); 
    //void reset(); //see if needed

};

class CgiHandler
{
  public:
    static bool execCgi(CgiProcess& cgi);
    static bool parseCgiOutput(CgiResponse& cgi_response, const std::string& raw_output);

  private:
    CgiHandler();

  // CGI Output parsing&validation. Need to be public because called from within readCGI
    static bool splitHeadersBody(const std::string& raw_output, CgiResponse& cgi_response);
    static bool parseHeaders(CgiResponse& cgi_response, const std::string& HeaderBlock);
    static bool isValidStatus(CgiResponse& cgi_response, const std::string& value);
    static bool isValidContentType(const std::string& ct);
    static bool isValidKey(const std::string& key);
    static bool isValidLocation(const std::string& location);
    //static void updateKeepAlive(bool& keep_alive, const std::map<std::string, std::string>& headers);

    //Cgi Setup
    static char** buildArgv (const CgiProcess& cgi);
    static char** envMapToChar(const std::map<std::string, std::string>& envMap );
      // static HttpResponse toHttpResponse(
      //     const CgiResponse& response
      // );
};

#endif