#include "../../include/cgi.hpp"
#include <sstream>
#include <cstring>


//called from CgiHandler::startProcess in ChildProcess to populate argv
char** CgiHandler::buildArgv(const std::string& ScriptPath, const std::string& InterpreterPath)
{
    char **argv = new char*[3];

    if (InterpreterPath.empty()) { //script is binary
        argv[0] = strdup(ScriptPath.c_str());
        argv[1] = NULL;
        argv[2] = NULL;
    }
    else {
        argv[0] = strdup(InterpreterPath.c_str());
        argv[1] = strdup(ScriptPath.c_str());
        argv[2] = NULL;
    }

    return argv;
    //no worry about freeing cause this is child process

    /* Example execution with Interpreter: /usr/bin/python3 /var/www/cgi-bin/hello.py
    binaryToExec = "/usr/bin/python3";
    argv[0]      = "/usr/bin/python3";
    argv[1]      = "/var/www/cgi-bin/hello.py";
    argv[2]      = NULL;

    Example execution of Script directly: /var/www/cgi-bin/cbinary.cgi (.cgi must be defined as cgi rule and checked for in isCGI)
    binaryToExec = "/var/www/cgi-bin/cbinary.cgi";
    argv[0]      = "/var/www/cgi-bin/cbinary.cgi";
    argv[1]      = NULL;
    */
}


//called from CgiHandler::startProcess in ChildProcess to populate argv
char** CgiHandler::envMapToChar(const std::map<std::string, std::string>& envMap)
{
    // Allocate space for N pointers + 1 terminating NULL pointer
    char** envp = new char*[envMap.size() + 1];

    size_t i = 0;
    for (std::map<std::string, std::string>::const_iterator it = envMap.begin();
         it != envMap.end(); ++it)
    {
        // Format each entry as "KEY=VALUE"
        std::string entry = it->first + "=" + it->second;
        
        // Allocate and copy into a mutable C-string
        envp[i] = new char[entry.size() + 1];
        std::strcpy(envp[i], entry.c_str());
        ++i;
    }

    // Must be NULL-terminated for execve
    envp[i] = NULL;

    return envp;
}


// C++98-compatible size_t -> string conversion
static std::string sizeToString(size_t n)
{
    std::ostringstream oss;
    oss << n;
    return oss.str();
}

//called from CgiHandler::startProcess in ChildProcess to populate env[][]
std::map<std::string, std::string> CgiHandler::buildEnv(const HttpRequest& req)
{
    std::map<std::string, std::string> env;
    
    env["GATEWAY_INTERFACE"]= "CGI/1.1";
    env["SERVER_PROTOCOL"]  = "HTTP/1.1";
    env["REDIRECT_STATUS"]  = "200";        // only for php-cgi
    env["REQUEST_METHOD"]   = req.method;
    if (!req.uri.raw_query.empty())
        env["QUERY_STRING"] = req.uri.raw_query; //Per RFC 3875 (CGI 1.1, Section 4.1.7)
    else
        env["QUERY_STRING"] = "";  //its ok if its empty
    env["SCRIPT_NAME"]     = req.uri.path;
    env["SCRIPT_FILENAME"] = "x";     //absolute path on disk, maybe pass it to the function
    env["PATH_INFO"]       = "x";     //need to research more

    if (req.method == "POST") {
        env["CONTENT_LENGTH"] = sizeToString(req.body.size()); //safer than relying on Header from Request

        //CGI specification (RFC 3875 § 4.1.3)
        std::map<std::string, std::string>::const_iterator ct_it = req.headers.find("content-type");
        if (ct_it != req.headers.end() && !ct_it->second.empty()) {
            env["CONTENT_TYPE"] = ct_it->second;
        }
        //if no content type is set, but request has a body: RFC says set to application/octet-stream
        else if (!req.body.empty()) {
            env["CONTENT_TYPE"] = "application/octet-stream";
        }
    }
    return env;
}