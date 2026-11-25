#ifndef CGI_HPP
#define CGI_HPP

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <fcntl.h>
#include <iostream>
#include <map>
#include <sstream>
#include <stdio.h>
#include <string>
#include <sys/types.h>
#include <sys/uio.h>
#include <sys/wait.h>
#include <unistd.h>
#include <vector>

#define MAX_CGI_OUTPUT         (128 * 1024 * 1024)
#define CGI_CLIENT_TIMEOUT_SEC 30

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
    void clear();

    bool                               cgi_keep_alive;
    int                                cgi_statusCode;
    size_t                             body_offset;
    std::string                        cgi_headers_raw;
    std::string                        cgi_statusMessage;
    std::map<std::string, std::string> cgi_headers;
    std::vector<std::string>           cgi_set_cookies;
};

struct CgiProcess
{
    CgiProcess();

    void reset();

    CgiState                           state;
    pid_t                              pid;
    int                                exit_status;
    int                                cgi_stdin;
    int                                cgi_stdout;
    size_t                             total_bytes_written;
    size_t                             total_bytes_read;
    bool                               eof_reached;
    bool                               child_exited;
    std::string                        raw_output;
    CgiResponse                        cgi_response;
    std::string                        script_path;
    std::string                        interpreter_path;
    std::map<std::string, std::string> env;
};

class CgiHandler
{
public:
    static bool execCgi(CgiProcess& cgi, const std::vector<int>& fds_to_close);
    static bool parseCgiOutput(CgiResponse& cgi_response, const std::string& raw_output);

private:
    // Static-only utility: not instantiable / copyable (declared, not defined)
    CgiHandler();
    CgiHandler(const CgiHandler& other);
    CgiHandler& operator=(const CgiHandler& other);
    ~CgiHandler();

    static bool splitHeadersBody(const std::string& raw_output, CgiResponse& cgi_response);
    static bool parseHeaders(CgiResponse& cgi_response, const std::string& headerBlock);
    static bool isValidStatus(CgiResponse& cgi_response, const std::string& value);
    static bool isValidContentType(const std::string& ct);
    static bool isValidKey(const std::string& key);
    static bool isValidLocation(const std::string& location);
    static void parseKeepAlive(bool& keep_alive, const std::map<std::string, std::string>& headers);
    static char** buildArgv(const CgiProcess& cgi);
    static char** envMapToChar(const std::map<std::string, std::string>& envMap);
};

#endif
