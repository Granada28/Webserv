#include "Server.hpp"

void Client::cgiKillProcess(Client& cli){
    CgiProcess& cgi = cli.cgi;
    if (cgi.pid <= 0)// no child, or already reaped
        return;                                       

    int status = 0;
    pid_t r = waitpid(cgi.pid, &status, WNOHANG);   //dont kill blindly, if already dead,  the pid_t could have been reused meanwhile
    if (r == 0)                                     // still running
    {
        kill(cgi.pid, SIGKILL);             // sends the termination signal, but it leaves behind an entry in the process table
        waitpid(cgi.pid, &status, 0);       // returns almost instantly after SIGKILL, Unlinks the child from the kernel's process table
    }
    cgi.pid = -1;                                     // r > 0 or r < 0: nothing left to reap
}



void Client::cgiUnregisterFd(int& fd, std::map<int, int>& cgi_client_map)
{
    if (fd == -1)
        return;
    epoll_ctl(epoll_fd, EPOLL_CTL_DEL, fd, NULL);
    close(fd);
    cgi_client_map.erase(fd);
    fd = -1;
}

void CgiProcess::reset()
{
    pid = -1;
    cgi_stdin = -1;
    cgi_stdout = -1;
    state = CGI_NOT_STARTED;
    eof_reached = false;
    child_exited = false;
    exit_status = 0;
    total_bytes_written = 0;
    total_bytes_read = 0;
    start_time = 0;
    script_path.clear();
    interpreter_path.clear();
    env.clear();
    raw_output.clear();
    cgi_response.clear();
}

void CgiResponse::clear()
{
    cgi_keep_alive = true;
    cgi_statusCode = 0;
    raw_headers.clear();
    cgi_statusMessage.clear();
    cgi_body.clear();
    body_offset = 0;
    cgi_headers.clear();
    cgi_set_cookies.clear();
}

void Client::cgiFail(int status, std::map<int, int>& cgi_client_map)
{
   if(cgi.state != CGI_COMPLETE){
    cgiUnregisterFd(cgi.cgi_stdin, cgi_client_map);     // epoll DEL, close, erase alias, set fd to -1 (safe to call twice)
    cgiUnregisterFd(cgi.cgi_stdout, cgi_client_map);    //
    Client::cgiKillProcess(*this);                              // kill if still running, waitpid
   }
   cgi.state = CGI_ERROR;
   this->sendErrorResponse(status);                      // queue the response, enable EPOLLOUT on the client socket
}

void Server::closeFd(int& fd)
{
    if (fd == -1)
        return;
    close(fd);
    fd = -1;
}

/*** Timeout Monitor ***
    Checks on things that DONT trigger an epoll event
    * Like overall CGI duration timeout and he Exit of a Process.
    * Already EXIT but no EOF yet
        - Server might take some time to read stdout because its large. 
        - We just close stdin and continue reading stdout. 
    * Crashing
        - Crashing actually triggers eof/epoll but checking for crash is inclueded anyway because we check cgi_check_child_exit(cli);
    * Zombies: EOF triggered but in that exact milisecond Child had not exited yet (because of how Unix cleans up a Process)
      - these CGIs get stored in _zombies and now is the time to clean them up
      - Go through zombie and check if they exited (should be true 99%). If they still havent (we know  they triggered EOF some ms ago) its ok to kill them.
*/ 
void Server::cgiCheckTimeout(Client& cli){
    CgiProcess& cgi = cli.cgi;

    if (cgi.state != CGI_RUNNING)
        return;

    std::cout << time(NULL) - cli.cgi.start_time << std::endl;
    //if (timestamp().tv_sec - cli._last_activity.tv_sec >= CGI_CLIENT_TIMEOUT_SEC)
    if (time(NULL) - cli.cgi.start_time >= CGI_CLIENT_TIMEOUT_SEC)
    {
        cli.cgiFail(504, _cgi_map); //Sets state to CGI_ERROR //504 for gateway timeout. The Server did not receive a timely response from the CGI process (Gateway) = 504 Gateway Timeout
        return;
    }
    
    // If child crashed, this function handles everything
    // If child is running, no action is taken, as no timeout limit is reached
    cgi_check_child_exit(cli); 

    // Safety unregistering of cgi stdin until Server has read all of output
    if (cgi.child_exited && !cgi.eof_reached){
        std::cout << "[DEBUG] CGI process exited, but stdout has not reached EOF yet." << std::endl;
        // Stop trying to write to cgi_stdin, while letting epoll drain any remaining bytes from cgi_stdout.
        cli.cgiUnregisterFd(cli.cgi.cgi_stdin, _cgi_map);
        return;
    }
}


bool Server::cgiAddToEpoll(const int& client_fd, const int& pipe_fd, uint32_t events)
{
    if (pipe_fd == -1)
        return false;

    epoll_event ev;
    std::memset(&ev, 0, sizeof(ev));
    ev.events  = events;
    ev.data.fd = pipe_fd;

    if (epoll_ctl(_epoll_fd, EPOLL_CTL_ADD, pipe_fd, &ev) < 0)
        return false;

    this->_cgi_map[pipe_fd] = client_fd;   // alias: pipe -> owning client
    return true;
}

bool set_nonblocking(const int& fd) {
    if (fd < 0) {
        return false;
    }

    int flags = fcntl(fd, F_GETFL, 0);
    if (flags == -1) {
        std::cerr << "[ERROR] fcntl(F_GETFL) failed on fd " << fd << std::endl;
        return false;
    }

    if (fcntl(fd, F_SETFL, flags | O_NONBLOCK) == -1) {
        std::cerr << "[ERROR] fcntl(F_SETFL, O_NONBLOCK) failed on fd " << fd << std::endl;
        return false;
    }

    return true;
}


/////////////For cgiStart.cpp


static std::string toString(long num) {
    if (num == 0)
        return "0";

    bool isNegative = false;
    if (num < 0) {
        isNegative = true;
        num = -num; // Safe because parameter is promoted to 'long'
    }

    std::string dest;
    while (num > 0) {
        dest.push_back(static_cast<char>('0' + (num % 10)));
        num /= 10;
    }
    if (isNegative) {
        dest.push_back('-');
    }

    std::reverse(dest.begin(), dest.end());
    return dest;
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
}

//called from CgiHandler::execCgi in ChildProcess to populate argv
char** CgiHandler::envMapToChar(const std::map<std::string, std::string>& envMap){
    
    char** envp = new char*[envMap.size() + 1]; // Allocate space for N pointers + 1 terminating NULL pointer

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
void Client::buildEnvMap()
{

    const HttpRequest& req = parser.request;

    cgi.env["GATEWAY_INTERFACE"] = "CGI/1.1";
    cgi.env["SERVER_PROTOCOL"]   = "HTTP/1.1";
    cgi.env["SERVER_SOFTWARE"]   = "webserv/1.0";
    cgi.env["REDIRECT_STATUS"]   = "200"; // Required by php-cgi

    // --- Server & Connection details ---
    cgi.env["SERVER_NAME"]       = parser.request.headers.at("host"); // Http request definetely has a Host header, otherwise the request would have been rejected earlier in the process.
    cgi.env["SERVER_PORT"]       = toString(_server_port); // Server port number (as a string)
    cgi.env["REMOTE_ADDR"]       = "127.0.0.1"; // 🚨 Placeholder for the client's IP address. In a real implementation, this should be set to the actual client IP.

    cgi.env["REQUEST_METHOD"]    = req.method;
    cgi.env["SCRIPT_NAME"]       = req.path;
    cgi.env["SCRIPT_FILENAME"]   = cgi.script_path; // Absolute filesystem path
    cgi.env["PATH"]              = "/usr/local/bin:/usr/bin:/bin";
    cgi.env["PATH_INFO"]         = req.path;
    cgi.env["REQUEST_URI"]       = req.path;
    if (!req.query.empty())
        cgi.env["REQUEST_URI"] += "?" + req.query;

    cgi.env["QUERY_STRING"]      = req.query; // Empty if no query string is present. Need to ensure req is clear, otherwise it may contain garbage data. This is set in HttpParser::parseRequestLine().
    if(req.method == "POST"){
        cgi.env["CONTENT_LENGTH"] = toString(req.body.size()); //safer than relying on Header from Request
        
        //CGI specification (RFC 3875 § 4.1.3): "The CONTENT_TYPE variable ... must be set to the MIME type of the entity body, or not set if the body is not present."
        //get content type from req if possible
        if (!req.content_type.empty()) {
            cgi.env["CONTENT_TYPE"] = req.content_type;
        }
        //if no conent type is set, but request has a body,  RFC says I should set it to application/octet-stream (RFC 2046 (MIME), RFC 2616 (HTTP/1.1), Section 7.2.1:)
        else if(!req.body.empty()){
            cgi.env["CONTENT_TYPE"] = "application/octet-stream";
        }
    }

    // Pass every request header as HTTP_<NAME> (RFC 3875 4.1.18), e.g. X-Secret-Header -> HTTP_X_SECRET_HEADER
    for (std::map<std::string, std::string>::const_iterator it = req.headers.begin();
         it != req.headers.end(); ++it)
    {
        std::string name = "HTTP_";
        for (size_t i = 0; i < it->first.size(); ++i) {
            char c = it->first[i];
            name += (c == '-') ? '_' : static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
        }
        cgi.env[name] = it->second;
    }
    std::map<std::string, std::string>::const_iterator ct = req.headers.find("content-type");
    if (req.method == "POST" && ct != req.headers.end() && !ct->second.empty())
        cgi.env["CONTENT_TYPE"] = ct->second;

}

CgiResponse::CgiResponse() 
    :   cgi_keep_alive(true),
        cgi_statusCode(0),
        body_offset(0)
    {}

CgiProcess::CgiProcess() 
    :   state(CGI_NOT_STARTED),
        pid(-1),
        start_time(0),
        exit_status(0),
        cgi_stdin(-1),
        cgi_stdout(-1),
        total_bytes_written(0),
        total_bytes_read(0), 
        eof_reached(false),
        child_exited(false)
        {}