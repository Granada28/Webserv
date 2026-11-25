#include <cstdio>

#include "Server.hpp"
#include "Cgi.hpp"
#include "Client.hpp"

uint32_t ipv4ToNetworkOrder(const std::string& ip)
{
    uint32_t result = 0;
    size_t   start = 0;
    for (int octet = 0; octet < 4; ++octet)
    {
        size_t   dot = ip.find('.', start);
        size_t   end = (dot == std::string::npos) ? ip.size() : dot;
        uint32_t val = 0;
        for (size_t i = start; i < end; ++i)
            val = val * 10 + static_cast<uint32_t>(ip[i] - '0');
        result = (result << 8) | (val & 0xFF);
        start = end + 1;
    }
    return htonl(result);
}

/**
 * @brief Util function that returns a "timespec" struct populated via
 * std::time()
 */
timespec timestamp()
{
    timespec ts;

    ts.tv_sec = std::time(NULL);
    ts.tv_nsec = 0;
    if (ts.tv_sec == static_cast<time_t>(-1))
        throw std::runtime_error("time error in timestamp()");
    return ts;
}

/**
 * @brief Deletion function for removing and cleaning up a client
 */
void Server::remove_client(int fd)
{
    std::map<int, Client*>::iterator it = _client_map.find(fd);
    if (it == _client_map.end())
        return;
    if (fd != -1)
    {
        std::cout << "Removing client fd:" << fd << std::endl;
        Client* cli = it->second;
        cli->cgiUnregisterFd(cli->cgi.cgi_stdin, _cgi_map);
        cli->cgiUnregisterFd(cli->cgi.cgi_stdout, _cgi_map);
        if (cli->cgi.pid > 0)
        {
            int status;
            if (waitpid(cli->cgi.pid, &status, WNOHANG) == 0)
            {
                kill(cli->cgi.pid, SIGKILL);
                waitpid(cli->cgi.pid, &status, 0);
            }
            cli->cgi.pid = -1;
        }
        epoll_ctl(_epoll_fd, EPOLL_CTL_DEL, fd, NULL);
        close(fd);
        delete it->second;
        _client_map.erase(it);
    }
}

void Server::remove_all_clients()
{
    while (!_client_map.empty())
    {
        std::map<int, Client*>::iterator it = _client_map.begin();
        int                              fd = it->first;
        remove_client(fd);
    }
}

Server::Server(const sockaddr_in& config, const ConfigParser& configParser)
    : config(configParser),
      _server_fd(-1),
      _epoll_fd(-1),
      _server_address(config),
      _next_session_id(1),
      _last_sweep(timestamp())
{
    _server_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (_server_fd == -1)
        std::cerr << "Socket went wrong" << std::endl;
}

Server::~Server()
{
    if (!_client_map.empty())
        this->remove_all_clients();
    for (size_t i = 0; i < _zombies.size(); ++i)
    {
        int status;
        waitpid(_zombies[i], &status, WNOHANG);
    }
    for (std::map<int, int>::iterator it = _listen_ports.begin(); it != _listen_ports.end(); ++it)
    {
        if (it->first != -1 && it->first != _server_fd)
            close(it->first);
    }
    if (_server_fd != -1)
        close(_server_fd);
    if (_epoll_fd != -1)
        close(_epoll_fd);
}

bool Server::createServer()
{
    int opt = 1;
    setsockopt(_server_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));
    if (bind(_server_fd, (struct sockaddr*)&_server_address, sizeof(_server_address)) == -1)
    {
        std::cerr << "Bind went wrong on port " << ntohs(_server_address.sin_port) << ": "
                  << std::strerror(errno) << std::endl;
        return false;
    }
    if (listen(_server_fd, MAX_CLIENT_AMOUNT) != 0)
    {
        std::cerr << "Listen went wrong on port " << ntohs(_server_address.sin_port) << ": "
                  << std::strerror(errno) << std::endl;
        return false;
    }
    fcntl(_server_fd, F_SETFL, O_NONBLOCK);
    int listen_port = static_cast<int>(ntohs(_server_address.sin_port));
    _listen_ports[_server_fd] = listen_port;
    _bound_addrs.push_back(
        std::make_pair(static_cast<uint32_t>(_server_address.sin_addr.s_addr), listen_port));
    return true;
}

bool Server::addListener(const std::string& host, int port)
{
    uint32_t ip_net = ipv4ToNetworkOrder(host);
    for (size_t i = 0; i < _bound_addrs.size(); ++i)
    {
        if (_bound_addrs[i].second == port &&
            (_bound_addrs[i].first == ip_net || _bound_addrs[i].first == 0))
            return true;
    }

    int fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd == -1)
        return false;

    int opt = 1;
    setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    sockaddr_in addr;
    std::memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_port = htons(static_cast<uint16_t>(port));
    addr.sin_addr.s_addr = ip_net;

    if (bind(fd, (struct sockaddr*)&addr, sizeof(addr)) == -1)
    {
        std::cerr << "Bind went wrong for " << host << ":" << port << ": " << std::strerror(errno)
                  << std::endl;
        close(fd);
        return false;
    }
    if (listen(fd, MAX_CLIENT_AMOUNT) != 0)
    {
        std::cerr << "Listen went wrong for " << host << ":" << port << ": " << std::strerror(errno)
                  << std::endl;
        close(fd);
        return false;
    }
    fcntl(fd, F_SETFL, O_NONBLOCK);

    epoll_event ev;
    std::memset(&ev, 0, sizeof(ev));
    ev.events = EPOLLIN;
    ev.data.fd = fd;
    if (epoll_ctl(_epoll_fd, EPOLL_CTL_ADD, fd, &ev) == -1)
    {
        close(fd);
        return false;
    }
    _listen_ports[fd] = port;
    _bound_addrs.push_back(std::make_pair(ip_net, port));
    std::cout << "Server listening on " << host << ":" << port << std::endl;
    return true;
}

bool Server::epollSetup()
{
    this->_epoll_fd = epoll_create(1);
    if (this->_epoll_fd == -1)
        return false;

    epoll_event server_event;
    std::memset(&server_event, 0, sizeof(server_event));
    server_event.events = EPOLLIN;
    server_event.data.fd = _server_fd;
    if (epoll_ctl(_epoll_fd, EPOLL_CTL_ADD, _server_fd, &server_event) == -1)
        return false;
    return true;
}

/**
 * @brief Insertion function for registering a new client
 */
void Server::new_client(int fd, int port)
{
    if (fd == -1)
        return;

    _client_map[fd] = new Client(fd, this->_epoll_fd, port, this->config);
}

// The listening sockets are level-triggered, so one accept() per epoll event is
// enough: if more connections are pending, epoll_wait() reports the fd again.
int Server::acceptClient(int listen_fd, int port)
{
    int client_fd = accept(listen_fd, NULL, NULL);
    if (client_fd == -1)
        return -1;

    if (fcntl(client_fd, F_SETFL, O_NONBLOCK) == -1)
    {
        close(client_fd);
        return -1;
    }
    epoll_event event;
    std::memset(&event, 0, sizeof(event));
    event.events = EPOLLIN;
    event.data.fd = client_fd;
    if (epoll_ctl(_epoll_fd, EPOLL_CTL_ADD, client_fd, &event) == -1)
    {
        close(client_fd);
        return -1;
    }
    new_client(client_fd, port);
    return client_fd;
}

void Client::resetAfterResponding()
{
    _bytes_sent = 0;
    _bytes_to_send = 0;
    response.reset();
    parser.reset();
    cgi.reset();
}

/**
 * @brief Sends the response safely even when send() cannot transmit the full
 * response at once
 */
bool Server::respond(Client& cli)
{
    ssize_t sent = 0;

    if (cli._bytes_to_send == 0)
    {
        if (cli.parser.request.method == "HEAD")
        {
            size_t hdr_end = cli.response.raw_response.find("\r\n\r\n");
            if (hdr_end != std::string::npos)
                cli.response.raw_response.erase(hdr_end + 4);
        }
        cli._bytes_sent = 0;
        cli._bytes_to_send = cli.response.raw_response.length();
    }
    sent = send(cli._client_fd, cli.response.raw_response.c_str() + cli._bytes_sent,
                cli._bytes_to_send - cli._bytes_sent, MSG_NOSIGNAL);
    if (sent <= 0)
    {
        remove_client(cli._client_fd);
        return false;
    }

    cli._bytes_sent += sent;
    cli._last_activity = timestamp();

    if (cli._bytes_sent == cli._bytes_to_send)
    {
        // std::cout << "[DEBUG] Finished sending response with status code:" <<
        // cli.response.statusCode << std::endl;
        if (cli.cgi.state == CGI_ZOMBIE && cli.cgi.pid > 0)
        {
            _zombies.push_back(cli.cgi.pid);
            cli.cgi.pid = -1;
        }
        if (cli.keep_alive != true)
        {
            if (cli.discard_request_body)
            {
                cli.resetAfterResponding();
                cli.registerEpoll(EPOLLIN);
                return true;
            }
            cli.resetAfterResponding();
            remove_client(cli._client_fd);
            return true;
        }

        cli.resetAfterResponding();
        cli.registerEpoll(EPOLLIN);
        cli._last_activity = timestamp();
        if (!cli.parser.InputBuffer().empty())
            process_input_buffer(cli);
        return true;
    }
    return true;
}

static std::string sizeToString(size_t n)
{
    std::ostringstream ss;
    ss << n;
    return ss.str();
}

// Keeps only the last path component and drops characters that could escape
// the upload directory or break the filesystem.
static std::string sanitizeFilename(const std::string& raw)
{
    std::string name = raw;
    size_t      slash = name.find_last_of("/\\");
    if (slash != std::string::npos)
        name = name.substr(slash + 1);
    std::string out;
    for (size_t i = 0; i < name.size(); ++i)
    {
        unsigned char c = static_cast<unsigned char>(name[i]);
        if (c >= 32 && c != 127 && c != '"')
            out += static_cast<char>(c);
    }
    if (out == "." || out == "..")
        return "";
    return out;
}

// Extracts the first file part of a multipart/form-data body.
// On success, data_start/data_len describe the file content inside `body`
// (no copy of a potentially huge body) and filename holds the client name.
static bool parseMultipart(const std::string& body, const std::string& content_type,
                           std::string& filename, size_t& data_start, size_t& data_len)
{
    size_t bpos = content_type.find("boundary=");
    if (bpos == std::string::npos)
        return false;
    std::string boundary = content_type.substr(bpos + 9);
    size_t      semi = boundary.find(';');
    if (semi != std::string::npos)
        boundary = boundary.substr(0, semi);
    if (boundary.size() >= 2 && boundary[0] == '"' && boundary[boundary.size() - 1] == '"')
        boundary = boundary.substr(1, boundary.size() - 2);
    if (boundary.empty())
        return false;

    const std::string delim = "--" + boundary;
    size_t            pos = body.find(delim);
    while (pos != std::string::npos)
    {
        size_t part_start = pos + delim.size();
        if (body.compare(part_start, 2, "--") == 0)
            break;
        if (body.compare(part_start, 2, "\r\n") != 0)
            return false;
        part_start += 2;

        size_t hdr_end = body.find("\r\n\r\n", part_start);
        if (hdr_end == std::string::npos)
            return false;
        std::string headers = body.substr(part_start, hdr_end - part_start);
        size_t      content_start = hdr_end + 4;
        size_t      next = body.find("\r\n" + delim, content_start);
        if (next == std::string::npos)
            return false;

        size_t fn = headers.find("filename=\"");
        if (fn != std::string::npos)
        {
            fn += 10;
            size_t fn_end = headers.find('"', fn);
            if (fn_end == std::string::npos)
                return false;
            filename = headers.substr(fn, fn_end - fn);
            data_start = content_start;
            data_len = next - content_start;
            return true;
        }
        pos = next + 2;
    }
    return false;
}

void Server::handlePost(Client& cli, const LocationBlock* loc)
{
    const std::string& body = cli.parser.request.body;

    cli.response.reset();
    if (loc != NULL && !loc->upload_store.empty())
    {
        size_t      data_start = 0;
        size_t      data_len = body.size();
        std::string part_filename;

        std::map<std::string, std::string>::const_iterator ct =
            cli.parser.request.headers.find("content-type");
        if (ct != cli.parser.request.headers.end() &&
            ct->second.compare(0, 19, "multipart/form-data") == 0)
        {
            if (!parseMultipart(body, ct->second, part_filename, data_start, data_len))
                return cli.sendErrorResponse(400);
            part_filename = sanitizeFilename(part_filename);
        }

        std::string uri = cli.parser.request.path;
        std::string name;
        size_t      slash = uri.find_last_of('/');
        if (slash != std::string::npos)
            name = uri.substr(slash + 1);
        if (name.empty() || uri == loc->path || uri == loc->path + "/")
        {
            static unsigned long counter = 0;
            if (!part_filename.empty())
                name = part_filename;
            else
                name = "upload_" + sizeToString(static_cast<size_t>(time(NULL))) + "_" +
                       sizeToString(counter++);
        }
        std::string dir = loc->upload_store;
        if (dir.empty() || dir[dir.size() - 1] != '/')
            dir += '/';
        std::string path = dir + name;

        struct stat sta;
        if (stat(path.c_str(), &sta) == 0 && !S_ISREG(sta.st_mode))
            return cli.sendErrorResponse(409);
        std::ofstream out(path.c_str(), std::ios::binary | std::ios::trunc);
        if (!out.is_open())
        {
            if (errno == EACCES)
                return cli.sendErrorResponse(403);
            if (errno == ENOENT)
                return cli.sendErrorResponse(404);
            return cli.sendErrorResponse(500);
        }
        if (data_len > 0)
            out.write(body.data() + data_start, static_cast<std::streamsize>(data_len));
        out.close();
        if (out.fail())
            return cli.sendErrorResponse(500);
        std::string loc_uri = loc->path;
        if (loc_uri.empty() || loc_uri[loc_uri.size() - 1] != '/')
            loc_uri += '/';
        cli.response.statusCode = "201";
        cli.response.statusMessage = "Created";
        cli.response.headers["Location"] = loc_uri + name;
        cli.response.body = "File uploaded: " + loc_uri + name + "\n";
    }
    else
    {
        cli.response.statusCode = "200";
        cli.response.statusMessage = "OK";
        cli.response.body = "POST received: " + sizeToString(body.size()) + " bytes\n";
    }
    // std::cout << "[DEBUG] End of Upload funtcion. Client fd: " <<
    // cli._client_fd << std::endl;
    cli.response.headers["Content-Type"] = "text/plain";
    cli.response.headers["Content-Length"] = sizeToString(cli.response.body.size());
    cli.response.headers["Connection"] = cli.keep_alive ? "keep-alive" : "close";
    cli.response.serialize();
    cli.registerEpoll(EPOLLOUT);
}

void Server::handleDelete(Client& cli)
{
    struct stat sta;

    if (stat(cli.targetPath().c_str(), &sta) == -1)
    {
        if (errno == ENOENT)
            return cli.sendErrorResponse(404);
        return cli.sendErrorResponse(500);
    }
    if (!S_ISREG(sta.st_mode))
        return cli.sendErrorResponse(403);
    if (std::remove(cli.targetPath().c_str()) != 0)
    {
        if (errno == EACCES)
            return cli.sendErrorResponse(403);
        return cli.sendErrorResponse(500);
    }
    cli.response.reset();
    cli.response.statusCode = "204";
    cli.response.statusMessage = "No Content";
    cli.response.headers["Content-Length"] = "0";
    cli.response.headers["Connection"] = cli.keep_alive ? "keep-alive" : "close";
    cli.response.serialize();
    cli.registerEpoll(EPOLLOUT);
}

void Server::handlePlainPost(Client& cli)
{
    cli.response.reset();
    cli.response.statusCode = "200";
    cli.response.statusMessage = "OK";
    cli.response.headers["Content-Length"] = "0";
    cli.response.headers["Connection"] = cli.keep_alive ? "keep-alive" : "close";
    cli.response.serialize();
    cli.registerEpoll(EPOLLOUT);
}

static std::string jsonEscape(const std::string& s)
{
    std::string out;
    for (size_t i = 0; i < s.size(); ++i)
    {
        unsigned char c = static_cast<unsigned char>(s[i]);
        if (c == '"' || c == '\\')
        {
            out += '\\';
            out += static_cast<char>(c);
        }
        else if (c == '\n')
            out += "\\n";
        else if (c == '\r')
            out += "\\r";
        else if (c == '\t')
            out += "\\t";
        else if (c >= 32)
            out += static_cast<char>(c);
    }
    return out;
}

static std::string cleanSessionUsername(const std::string& raw)
{
    std::string s = raw;
    if (s.compare(0, 9, "username=") == 0)
        s.erase(0, 9);
    else if (s.compare(0, 5, "name=") == 0)
        s.erase(0, 5);
    size_t first = s.find_first_not_of(" \t\r\n");
    if (first == std::string::npos)
        return "";
    size_t last = s.find_last_not_of(" \t\r\n");
    s = s.substr(first, last - first + 1);
    std::string cleaned;
    for (size_t i = 0; i < s.size() && cleaned.size() < 64; ++i)
    {
        unsigned char c = static_cast<unsigned char>(s[i]);
        if (c >= 32 && c != 127)
            cleaned += static_cast<char>(c);
    }
    return cleaned;
}

void Server::handleSession(Client& cli)
{
    const std::string& method = cli.parser.request.method;
    std::string        sid = cli.parser.request.getCookie("webserv_sid");
    time_t             now = timestamp().tv_sec;

    cli.response.reset();
    cli.response.statusCode = "200";
    cli.response.statusMessage = "OK";
    cli.response.headers["Content-Type"] = "application/json";

    if (method == "DELETE")
    {
        if (!sid.empty())
            _sessions.erase(sid);
        cli.response.body = "{\"active\":false,\"message\":\"Session cleared\"}\n";
        cli.response.addCookie("webserv_sid", "", "/", 0, true);
        cli.response.addCookie("webserv_session", "", "/", 0, false);
        cli.response.addCookie("webserv_visits", "", "/", 0, false);
    }
    else
    {
        std::map<std::string, SessionData>::iterator it = _sessions.find(sid);
        if (it == _sessions.end())
        {
            std::string new_id = "sess_" + sizeToString(static_cast<size_t>(now)) + "_" +
                                 sizeToString(_next_session_id++);
            SessionData data;
            data.id = new_id;
            data.username = "Guest";
            data.visits = 0;
            data.created_at = now;
            data.last_seen = now;
            _sessions[new_id] = data;
            it = _sessions.find(new_id);
        }
        SessionData& sess = it->second;
        sess.last_seen = now;
        if (method == "POST")
        {
            std::string uname = cleanSessionUsername(cli.parser.request.body);
            if (!uname.empty())
                sess.username = uname;
            if (sess.visits == 0)
                sess.visits = 1;
        }
        else
        {
            ++sess.visits;
        }

        cli.response.body = "{\"session_id\":\"" + jsonEscape(sess.id) + "\",\"username\":\"" +
                            jsonEscape(sess.username) +
                            "\",\"visits\":" + sizeToString(static_cast<size_t>(sess.visits)) +
                            ",\"active\":true}\n";
        cli.response.addCookie("webserv_sid", sess.id, "/", 3600, true);
        cli.response.addCookie("webserv_session", "active", "/", 3600, false);
        cli.response.addCookie("webserv_visits", sizeToString(static_cast<size_t>(sess.visits)),
                               "/", 3600, false);
    }

    cli.response.headers["Content-Length"] = sizeToString(cli.response.body.size());
    cli.response.headers["Connection"] = cli.keep_alive ? "keep-alive" : "close";
    cli.response.serialize();
    cli.registerEpoll(EPOLLOUT);
}

Client* Server::findOwner(int fd)
{
    std::map<int, int>::iterator cgiFd = _cgi_map.find(fd);
    int                          owner = -1;
    if (cgiFd != _cgi_map.end())
        owner = cgiFd->second;
    else
        owner = fd;

    std::map<int, Client*>::iterator c = _client_map.find(owner);
    if (c == _client_map.end())
        return NULL;
    return c->second;
}

bool Server::epollLoop()
{
    epoll_event* events = this->_events;

    if (man_interrupt == false)
    {
        int n = epoll_wait(_epoll_fd, events, MAX_CLIENT_AMOUNT, 1000);
        for (int i = 0; i < n; i++)
        {
            int      epoll_notified_fd = events[i].data.fd;
            uint32_t ev_mask = events[i].events;

            std::map<int, int>::const_iterator lit = _listen_ports.find(epoll_notified_fd);
            if (lit != _listen_ports.end())
            {
                try
                {
                    this->acceptClient(lit->first, lit->second);
                }
                catch (const std::exception& e)
                {
                    std::cerr << "acceptClient error: " << e.what() << std::endl;
                }
                continue;
            }

            Client* owner = findOwner(epoll_notified_fd);
            if (!owner)
                continue;
            Client& cli = *owner;
            try
            {
                if (epoll_notified_fd == cli.cgi.cgi_stdin)
                {
                    if (ev_mask & (EPOLLOUT | EPOLLERR))
                        writeCgi(cli);
                }
                else if (epoll_notified_fd == cli.cgi.cgi_stdout)
                {
                    if (ev_mask & (EPOLLIN | EPOLLHUP | EPOLLERR))
                        readCgi(cli);
                }
                else if (epoll_notified_fd == cli._client_fd)
                {
                    // A half-close (EPOLLRDHUP) is not fatal: the peer may still be
                    // waiting for the response. recv() == 0 / send() failure handle it.
                    if (ev_mask & (EPOLLERR | EPOLLHUP))
                    {
                        remove_client(cli._client_fd);
                        continue;
                    }
                    if (ev_mask & EPOLLOUT)
                        this->respond(cli);
                    else if (ev_mask & EPOLLIN)
                        handleClientRead(cli);
                }
            }
            catch (const std::exception& e)
            {
                std::cerr << e.what() << '\n';
                remove_client(cli._client_fd);
            }
        }
        time_t now = timestamp().tv_sec;
        if (now - _last_sweep.tv_sec >= SWEEP_INTERVAL_SEC)
            timeoutMonitor(now);
    }
    return true;
}

void Server::timeoutMonitor(time_t now)
{
    for (size_t i = 0; i < _zombies.size();)
    {
        int   status;
        pid_t r = waitpid(_zombies[i], &status, WNOHANG);
        if (r == 0)
        {
            kill(_zombies[i], SIGKILL);
            waitpid(_zombies[i], &status, 0);
            _zombies.erase(_zombies.begin() + i);
        }
        else
        {
            _zombies.erase(_zombies.begin() + i);
        }
    }

    for (std::map<std::string, SessionData>::iterator sit = _sessions.begin();
         sit != _sessions.end();)
    {
        std::map<std::string, SessionData>::iterator cur = sit++;
        if (now - cur->second.last_seen > 3600)
            _sessions.erase(cur);
    }

    std::map<int, Client*>::iterator it = _client_map.begin();
    while (it != _client_map.end())
    {
        std::map<int, Client*>::iterator current = it++;

        int     fd = current->first;
        Client& cli = *current->second;

        if (cli.cgi.state == CGI_RUNNING)
        {
            cgiCheckTimeout(cli);
            continue;
        }
        else if (cli.cgi.state == CGI_ZOMBIE)
        {
            // std::cout << "[DEBUG] Cleaning up Zombie" << std::endl;
            cli.cgiKillProcess(cli);
            cli.cgi.state = CGI_COMPLETE;
        }
        else if (cli.discard_request_body && now - cli._last_activity.tv_sec >= 2)
        {
            remove_client(fd);
        }
        else if (now - cli._last_activity.tv_sec > CLIENT_TIMEOUT_SEC)
        {
            std::cout << "[TIMEOUT] Client fd:" << fd << " timed out after "
                      << (now - cli._last_activity.tv_sec) << "s of inactivity" << std::endl;
            remove_client(fd);
        }
    }
    _last_sweep.tv_sec = now;
}
