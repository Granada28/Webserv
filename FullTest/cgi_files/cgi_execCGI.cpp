#include "Cgi.hpp"
#include "Client.hpp"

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

    const HttpRequest& req = cli.getParser()._req;

    env["GATEWAY_INTERFACE"] = "CGI/1.1";
    env["SERVER_PROTOCOL"]   = "HTTP/1.1";
    env["SERVER_SOFTWARE"]   = "webserv/1.0";
    env["REDIRECT_STATUS"]   = "200"; // Required by php-cgi

    // --- Server & Connection details ---
    env["SERVER_NAME"]       = cli.getParser()._req.headers.at("host"); // Http request definetely has a Host header, otherwise the request would have been rejected earlier in the process.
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



// setup pipes, execute child process, store cgi pipe fds inside Client struct, return.
//pipes are uni-directional => Either child OR parent writes to it.
//Get: Only Child writes Script result to parent. Parent does not write to child. (Parent passed Query to Child via argv[), not via pipe]
//POST: Both need to write to each other (Parent writes Body to Child, Child writes result back to Parent)
//I always setup both pipes, because its not much complexity to close unnecesary pipes.
bool CgiHandler::execCgi(CgiProcess& _cgi, Client& cli)
{
    
    
    int parent_to_child[2]; // Parent writes -- child reads HTTP Body // only needed for POST
    if (pipe(parent_to_child) < 0) {
        return false;
    }

    int child_to_parent[2];  // Child writes -- parent reads CGI Response result //always needed
    if (pipe(child_to_parent) < 0) {
        close(parent_to_child[0]); // Closes read end of first pipe
        close(parent_to_child[1]); // Closes write end of first pipe
        return false;
    }

    int pid = fork();
    if (pid < 0) {
        close(parent_to_child[0]); close(parent_to_child[1]);
        close(child_to_parent[0]); close(child_to_parent[1]);
        return false;
    }
    //std::cout << "[DEBUG CHILD] Forked CGI child process with PID: " << _cgi.pid << std::endl;
    if(pid == 0){//this is the child process. Parent has pid > 0

        
        dup2(child_to_parent[1], STDOUT_FILENO);    //child must always write to pipe
        dup2(parent_to_child[0], STDIN_FILENO);     //direct child stdin to read from parent, in case of GET, stdin will be "ignored": parent closes write end immediatly, does not affect child

        //close all fds the Child will not use anymore
        close(parent_to_child[0]); close(parent_to_child[1]);
        close(child_to_parent[0]); close(child_to_parent[1]);

        //std::cerr << "[DEBUG CHILD] builing envMap executing CGI script..." << std::endl;

        std::map<std::string, std::string> envMap = CgiHandler::buildEnv(cli);  //convert HTTP Request data to env for child use map first. convert to char** for execve() later
        //std::cerr << "[DEBUG CHILD] CGI Environment Variables built successfully." << std::endl;
        char** env  = CgiHandler::envMapToChar(envMap); //execve expects c style
        char** argv = CgiHandler::buildArgv(cli.getCgiProcess()); // e.g. "/usr/bin/python3" or ""

/////////// 🚧 TESTING envMap and char** env
        // std::cerr << "--- MAP CGI Environment Variables (" << envMap.size() << ") ---" << std::endl;
        // for (std::map<std::string, std::string>::const_iterator it = envMap.begin(); it != envMap.end(); ++it) {
        //     std::cerr << it->first << "=" << it->second << std::endl;
        // }
        // std::cerr << "------------------------------------------" << std::endl;

        // // Using a standard loop
        // std::cerr << "--- Formatted char** env ---" << std::endl;
        // for (size_t i = 0; env && env[i] != NULL; ++i) {
        //     std::cerr << "[" << i << "] " << env[i] << std::endl;
        // }
        // std::cerr << "----------------------------" << std::endl;    
/////////// 🚧 end
        
        //const char* binaryToExec = "Quatsch";     //🚧 
        const char* binaryToExec = _cgi.interpreter_path.empty() ? _cgi.script_path.c_str() : _cgi.interpreter_path.c_str();

        execve(binaryToExec, argv, env);
        perror("execve");
        (void)argv;
        _exit(127); // MUST exit immediately; use _exit instead of exit to avoid flushing parent buffers    

    }
    //Parent Process
    close(child_to_parent[1]); 
    close(parent_to_child[0]); //close fds the parent doesnt need (it will not write to childs pipe, it will not read from its own pipe)    
    
    // Safe pipe fds for epollsetup before returning
    _cgi.cgi_stdout = child_to_parent[0];        //parent always reads from child
    _cgi.cgi_stdin = parent_to_child[1];   // Safe fds for epollsetup before returning

    _cgi.pid = pid;
    _cgi.start_time = time(NULL);
    _cgi.is_active = true;
    
    return true; //all good in parent process
}