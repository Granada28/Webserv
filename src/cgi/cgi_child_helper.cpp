#include "../../include/cgi.hpp"


//called from CgiHandler::startProcess in ChildProcess to populate argv
char** buildArgv(const std::string& ScriptPath, const std::string& InterpreterPath ){

    char **argv = new argv*[3];

    if(InterpreterPath.empty()){//script is binary
        argv[0] = strdup(scriptPath.c_str());
        argv[1] = NULL;
        argv[2] = NULL;
    }
    else{
        argv[0] = strdup(interpreterPath.c_str());
        argv[1] = strdup(scriptPath.c_str());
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
char** envMapToChar(const std::map<std::string, std::string>& envMap){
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


//called from CgiHandler::startProcess in ChildProcess to populate env[][]
std::map<std::string, std::string> CgiHandler::buildEnv(const HttpRequest& req)
{
    std::map<std::string, std::string> env;
    
    env["GATEWAY_INTERFACE"]= "CGI/1.1";
    env["SERVER_PROTOCOL"]  = "HTTP/1.1";
    env["REDIRECT_STATUS"]  = "200";        // only for php-cgi
    env["REQUEST_METHOD"]   = req.method;
    if(!req.uri.raw_query.empty())
        env["QUERY_STRING"] = req.uri.raw_query; //Per RFC 3875 (CGI 1.1, Section 4.1.7): "The QUERY_STRING variable contains a URL-encoded search or parse string; it is not decoded by the server."
    else
        env["QUERY_STRING"] = "";  //its ok if its empty
    env["SCRIPT_NAME"] = req.uri.path;
    env["SCRIPT_FILENAME"] =  "x";     //absolute path on disk, maybe pass it to the function
    env["PATH_INFO"] = "x"; //need to reasearch more


    if(req.method == "POST"){
        env["CONTENT_LENGTH"] = std::to_string(req.body.size()); //safer than relying on Header from Request
        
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
    return env;
}