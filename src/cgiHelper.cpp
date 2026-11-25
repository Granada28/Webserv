#include "Server.hpp"

void Client::cgiKillProcess(Client& cli)
{
    CgiProcess& cgi = cli.cgi;
    if (cgi.pid <= 0)
        return;

    int   status = 0;
    pid_t r = waitpid(cgi.pid, &status, WNOHANG);
    if (r == 0)
    {
        kill(cgi.pid, SIGKILL);
        waitpid(cgi.pid, &status, 0);
    }
    cgi.pid = -1;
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
    script_path.clear();
    interpreter_path.clear();
    env.clear();
    if (raw_output.capacity() > 65536)
        std::string().swap(raw_output);
    else
        raw_output.clear();
    cgi_response.clear();
}

void CgiResponse::clear()
{
    cgi_keep_alive = true;
    cgi_statusCode = 0;
    body_offset = 0;
    cgi_headers_raw.clear();
    cgi_statusMessage.clear();
    cgi_headers.clear();
    cgi_set_cookies.clear();
}

void Client::cgiFail(int status, std::map<int, int>& cgi_client_map)
{
    if (cgi.state != CGI_COMPLETE)
    {
        cgiUnregisterFd(cgi.cgi_stdin, cgi_client_map);
        cgiUnregisterFd(cgi.cgi_stdout, cgi_client_map);
        Client::cgiKillProcess(*this);
    }
	std::string().swap(cgi.raw_output);
    cgi.state = CGI_ERROR;
    this->sendErrorResponse(status);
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
    * Like CGI inactivity timeout and the Exit of a Process.
    * Already EXIT but no EOF yet
        - Server might take some time to read stdout because its large.
        - We just close stdin and continue reading stdout.
    * Crashing
        - Crashing actually triggers eof/epoll but checking for crash is
   included anyway because we check cgi_check_child_exit(cli);
    * Zombies: EOF triggered but in that exact millisecond Child had not exited
   yet (because of how Unix cleans up a Process)
        - these CGIs get stored in _zombies and reaped during sweeps
*/
void Server::cgiCheckTimeout(Client& cli)
{
    CgiProcess& cgi = cli.cgi;

    if (cgi.state != CGI_RUNNING)
        return;

    if (timestamp().tv_sec - cli._last_activity.tv_sec >= CGI_CLIENT_TIMEOUT_SEC)
    {
        cli.cgiFail(504, _cgi_map);
        return;
    }

    cgi_check_child_exit(cli);

    if (cgi.child_exited && !cgi.eof_reached)
    {
        // std::cout << "[DEBUG] CGI process exited, but stdout has not reached EOF
        // yet." << std::endl;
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
    ev.events = events;
    ev.data.fd = pipe_fd;

    if (epoll_ctl(_epoll_fd, EPOLL_CTL_ADD, pipe_fd, &ev) < 0)
        return false;

    this->_cgi_map[pipe_fd] = client_fd;
    return true;
}

bool set_nonblocking(const int& fd)
{
    if (fd < 0)
        return false;

    if (fcntl(fd, F_SETFL, O_NONBLOCK) == -1)
    {
        std::cerr << "[ERROR] fcntl(F_SETFL, O_NONBLOCK) failed on fd " << fd << std::endl;
        return false;
    }

    return true;
}

static std::string toString(long num)
{
    if (num == 0)
        return "0";

    bool isNegative = false;
    if (num < 0)
    {
        isNegative = true;
        num = -num;
    }

    std::string dest;
    while (num > 0)
    {
        dest.push_back(static_cast<char>('0' + (num % 10)));
        num /= 10;
    }
    if (isNegative)
        dest.push_back('-');

    std::reverse(dest.begin(), dest.end());
    return dest;
}

static char* dupString(const std::string& s)
{
    char* copy = new char[s.size() + 1];
    std::strcpy(copy, s.c_str());
    return copy;
}

// Called from CgiHandler::execCgi in child process to populate argv
char** CgiHandler::buildArgv(const CgiProcess& cgi)
{
    char** argv = new char*[3];

    if (cgi.interpreter_path.empty())
    {
        argv[0] = dupString(cgi.script_path);
        argv[1] = NULL;
        argv[2] = NULL;
    }
    else
    {
        argv[0] = dupString(cgi.interpreter_path);
        argv[1] = dupString(cgi.script_path);
        argv[2] = NULL;
    }

    return argv;
}

// Called from CgiHandler::execCgi in child process to populate envp
char** CgiHandler::envMapToChar(const std::map<std::string, std::string>& envMap)
{
    char** envp = new char*[envMap.size() + 1];

    size_t i = 0;
    for (std::map<std::string, std::string>::const_iterator it = envMap.begin(); it != envMap.end();
         ++it)
    {
        std::string entry = it->first + "=" + it->second;
        envp[i] = new char[entry.size() + 1];
        std::strcpy(envp[i], entry.c_str());
        ++i;
    }

    envp[i] = NULL;
    return envp;
}

// Called from Server::serve_Cgi to populate cgi.env
void Client::buildEnvMap()
{
    const HttpRequest& req = parser.request;

    cgi.env["GATEWAY_INTERFACE"] = "CGI/1.1";
    cgi.env["SERVER_PROTOCOL"] = "HTTP/1.1";
    cgi.env["SERVER_SOFTWARE"] = "webserv/1.0";
    cgi.env["REDIRECT_STATUS"] = "200";

    std::string server_name = parser.validHostname();
    cgi.env["SERVER_NAME"] = server_name.empty() ? "localhost" : server_name;
    cgi.env["SERVER_PORT"] = toString(_server_port);
    cgi.env["REMOTE_ADDR"] = "127.0.0.1";

    cgi.env["REQUEST_METHOD"] = req.method;
    cgi.env["SCRIPT_NAME"] = req.path;
    cgi.env["SCRIPT_FILENAME"] = cgi.script_path;
    cgi.env["PATH"] = "/usr/local/bin:/usr/bin:/bin";
    cgi.env["PATH_INFO"] = req.path;
    cgi.env["REQUEST_URI"] = req.path;
    if (!req.query.empty())
        cgi.env["REQUEST_URI"] += "?" + req.query;

    cgi.env["QUERY_STRING"] = req.query;
    if (req.method == "POST")
    {
        cgi.env["CONTENT_LENGTH"] = toString(req.body.size());
        if (!req.content_type.empty())
            cgi.env["CONTENT_TYPE"] = req.content_type;
        else if (!req.body.empty())
            cgi.env["CONTENT_TYPE"] = "application/octet-stream";
    }

    for (std::map<std::string, std::string>::const_iterator it = req.headers.begin();
         it != req.headers.end(); ++it)
    {
        std::string name = "HTTP_";
        for (size_t i = 0; i < it->first.size(); ++i)
        {
            char c = it->first[i];
            name +=
                (c == '-') ? '_' : static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
        }
        cgi.env[name] = it->second;
    }

    std::map<std::string, std::string>::const_iterator ct = req.headers.find("content-type");
    if (req.method == "POST" && ct != req.headers.end() && !ct->second.empty())
        cgi.env["CONTENT_TYPE"] = ct->second;
}

CgiResponse::CgiResponse() : cgi_keep_alive(true), cgi_statusCode(0), body_offset(0) {}

CgiProcess::CgiProcess()
    : state(CGI_NOT_STARTED),
      pid(-1),
      exit_status(0),
      cgi_stdin(-1),
      cgi_stdout(-1),
      total_bytes_written(0),
      total_bytes_read(0),
      eof_reached(false),
      child_exited(false)
{
}
