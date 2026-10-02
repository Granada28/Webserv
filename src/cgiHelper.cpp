

#include "Server.hpp"


# include <sys/epoll.h>

bool add_to_epoll(const int& epoll_fd, const int& fd, uint32_t events) {
    if (epoll_fd < 0 || fd < 0) {
        return false;
    }

    struct epoll_event ev;
    // Zero out the struct to prevent valgrind / uninitialized memory warnings
    std::memset(&ev, 0, sizeof(ev));

    ev.events = events;
    ev.data.fd = fd;

    if (epoll_ctl(epoll_fd, EPOLL_CTL_ADD, fd, &ev) == -1) {
        std::cerr << "[ERROR] epoll_ctl(EPOLL_CTL_ADD) failed for fd " << fd 
                  << ": " << std::strerror(errno) << std::endl;
        return false;
    }

    return true;
}

bool set_nonblocking(const int& fd) {
    if (fd < 0) {
        return false;
    }

    int flags = fcntl(fd, F_GETFL, 0);
    if (flags == -1) {
        std::cerr << "[ERROR] fcntl(F_GETFL) failed on fd " << fd 
                  << ": " << std::strerror(errno) << std::endl;
        return false;
    }

    if (fcntl(fd, F_SETFL, flags | O_NONBLOCK) == -1) {
        std::cerr << "[ERROR] fcntl(F_SETFL, O_NONBLOCK) failed on fd " << fd 
                  << ": " << std::strerror(errno) << std::endl;
        return false;
    }

    return true;
}

/// no class assigned yet
static bool checkextension(const std::string& path, const std::string& ext){

    if (path.length() >= ext.length())
    {
        if(path.compare(path.length() - ext.length(), ext.length(), ext) == 0)
            return true;
    }
    return false;       
}

// Checks if Interpreter is needed, Interpreter exists with -xpermission, if Script has -r(or -x) persmissions
// Populates cli.CgiProcess.script_path and cli.CgiProcess.interpreter_path.
// return 200 on success, or an HTTP error status code (403, 404, 500)
// called from respond() to check extensions
void Client::static_or_cgi(const LocationBlock* loc){
    
    _cgi.script_path = _targetPath; //resolved by get_target_path() and resolve_target() before this function is called
    
    if (checkextension(_cgi.script_path, ".py")){
        
        if(loc->cgiPath.empty()){                               // Interpreter Path MUST be specified in locBLock for .py scripts
            _statusCode = 500;                                  //send 500 Internal Server Error to client because the CGI process could not be started
        }
        else if (access(loc->cgiPath.c_str(), X_OK) != 0){           // Interpreter File MUST exist and be executable                            
            _statusCode = 500;                                  // host fault (Misconfiguration)
        }
        else if (access(_cgi.script_path.c_str(), R_OK) != 0){       // The script File only needs read (-r) permissions because the interpreter reads it                  
            _statusCode = 403;// Forbidden: script cannot be read
        }
        else{
            _type = RES_CGI_SCRIPT; //set resource type to CGI
            _cgi.interpreter_path = loc->cgiPath;                   // overwrites save for exec, otherwise empty string
        }                              
    }
    else if (checkextension(_cgi.script_path, ".cgi")){
        if (access(_cgi.script_path.c_str(),R_OK | X_OK) != 0){ // Binary script must have read and execute permissions
            _statusCode = 403;                                  // Forbidden, server understands, but refuses request
        }
        else{
            _type = RES_CGI_SCRIPT;
            _cgi.interpreter_path = "";                             //no interpreter needed                                 //success, script is valid and can be executed
        }
    }
    else
        _type = RES_STATIC_FILE;
    return;

}



/////////////For cgiStart.cpp

template <typename T>
static std::string toString(T val)
{
    std::stringstream ss;
    ss << val;
    return ss.str();
}


//called from CgiHandler::execCgi in ChildProcess to populate argv
char** CgiHandler::buildArgv(const CgiProcess& cgi){

    char **argv = new char*[3];

    if(cgi.interpreter_path.empty()){//script is binary
        argv[0] = strdup(cgi.script_path.c_str());
        argv[1] = NULL;
        argv[2] = NULL;
    }
    else{
        argv[0] = strdup(cgi.interpreter_path.c_str());
        argv[1] = strdup(cgi.script_path.c_str());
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


//called from CgiHandler::execCgi in ChildProcess to populate argv
char** CgiHandler::envMapToChar(const std::map<std::string, std::string>& envMap){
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


//called from CgiHandler::execCgi in ChildProcess to populate env[][]
std::map<std::string, std::string> CgiHandler::buildEnv(const Client& cli)
{
    std::map<std::string, std::string> env;

    const HttpRequest& req = cli.parser.request;

    env["GATEWAY_INTERFACE"] = "CGI/1.1";
    env["SERVER_PROTOCOL"]   = "HTTP/1.1";
    env["SERVER_SOFTWARE"]   = "webserv/1.0";
    env["REDIRECT_STATUS"]   = "200"; // Required by php-cgi

    // --- Server & Connection details ---
    env["SERVER_NAME"]       = cli.parser.request.headers.at("host"); // Http request definetely has a Host header, otherwise the request would have been rejected earlier in the process.
    env["SERVER_PORT"]       = toString(cli.getServerPort());
    env["REMOTE_ADDR"]       = "127.0.0.1"; // 🚨 Placeholder for the client's IP address. In a real implementation, this should be set to the actual client IP.

    env["REQUEST_METHOD"]    = req.method;
    env["SCRIPT_NAME"]       = req.path;
    env["SCRIPT_FILENAME"]   = cli.getCgiProcess().script_path; // Absolute filesystem path
    env["PATH"]              = "/usr/local/bin:/usr/bin:/bin";
    env["PATH_INFO"]         = ""; //need to reasearch more

    env["QUERY_STRING"]      = req.query; // Empty if no query string is present. Need to ensure req is clear, otherwise it may contain garbage data. This is set in HttpParser::parseRequestLine().
    if(req.method == "POST"){
        env["CONTENT_LENGTH"] = toString(req.body.size()); //safer than relying on Header from Request
        
        //CGI specification (RFC 3875 § 4.1.3): "The CONTENT_TYPE variable ... must be set to the MIME type of the entity body, or not set if the body is not present."
        //get content type from req if possible
        if (!req.content_type.empty()) {
            env["CONTENT_TYPE"] = req.content_type;
        }
        //if no conent type is set, but request has a body,  RFC says I should set it to application/octet-stream (RFC 2046 (MIME), RFC 2616 (HTTP/1.1), Section 7.2.1:)
        else if(!req.body.empty()){
            env["CONTENT_TYPE"] = "application/octet-stream";
        }
    }

    //optional, look for common headers and set them if they exist
    if (req.headers.find("cookie") != req.headers.end()) { 
        env["HTTP_COOKIE"] = req.headers.at("cookie");
    }

    return env;
}