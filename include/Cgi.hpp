#ifndef CGI_HPP
#define CGI_HPP

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <map>
#include <sstream>
#include <string>
#include <vector>

# include <iostream>
# include <cstring>
# include <fcntl.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/uio.h>
#include <sys/wait.h>
#include <stdio.h>

#include <ctime>

#define MAX_CGI_OUTPUT (128 * 1024 * 1024) // 128 MB
#define CGI_CLIENT_TIMEOUT_SEC 30 // seconds without any CGI pipe activity

//int test_waitpid(Client& cli); //for testing
enum CgiState
{
    CGI_NOT_STARTED,
    CGI_RUNNING,
    CGI_COMPLETE,
    CGI_ZOMBIE,
    CGI_ERROR
};

struct CgiResponse
{
    CgiResponse();
    void                                clear();
    bool                                cgi_keep_alive;
    int                                 cgi_statusCode;
    std::string                         raw_headers; // Raw output from the CGI script, including headers and body
    std::string                         cgi_statusMessage;
    std::string                         cgi_body;
    size_t                              body_offset;
    std::map<std::string, std::string>  cgi_headers;
    std::vector<std::string>            cgi_set_cookies;
};

struct CgiProcess
{
    CgiProcess();

    CgiState    state;
    pid_t       pid;
    time_t      start_time;
    int         exit_status;
    int         cgi_stdin;
    int         cgi_stdout;
    size_t      total_bytes_written;  //to childs  stdin
    size_t      total_bytes_read;     //from child stdout

    bool        eof_reached;   // Set to true when read() == 0
    bool        child_exited;  // Set to true when waitpid() > 0
    std::string raw_output;
    CgiResponse cgi_response;

    std::string script_path;
    std::string interpreter_path;
    std::map<std::string, std::string> env;

	void reset();

};

class CgiHandler
{
public:
  static bool execCgi(CgiProcess& cgi);
  static bool parseCgiOutput(CgiResponse& cgi_response, const std::string& raw_output);

private:
  CgiHandler();

  // Parsing CGI output
  static bool splitHeadersBody(const std::string& raw_output, CgiResponse& cgi_response);
  static bool parseHeaders(CgiResponse& cgi_response, const std::string& HeaderBlock);
  static bool isValidStatus(CgiResponse& cgi_response, const std::string& value);
  static bool isValidContentType(const std::string& ct);
  static bool isValidKey(const std::string& key);
  static bool isValidLocation(const std::string& location);
  static void parseKeepAlive(bool& keep_alive, const std::map<std::string, std::string>& headers);

  //Cgi Setup
  static char** buildArgv (const CgiProcess& cgi);
  static char** envMapToChar(const std::map<std::string, std::string>& envMap );

};

#endif