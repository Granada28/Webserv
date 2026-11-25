#ifndef SERVER_HPP
#define SERVER_HPP

#include "Client.hpp"
#include "ConfigParser.hpp"
#include "Responder.hpp"
#include "Webserv.hpp"

struct SessionData
{
    std::string id;
    std::string username;
    long        visits;
    time_t      created_at;
    time_t      last_seen;
};

class Server
{
public:
    Server(const sockaddr_in& config, const ConfigParser& configParser);
    ~Server();

    bool createServer();
    bool addListener(const std::string& host, int port);
    bool epollLoop();
    bool epollSetup();
    bool respond(Client& cli);

    int     acceptClient(int listen_fd, int port);
    Client* findOwner(int fd);
    bool    handleClientRead(Client& cli);
    void    readCgi(Client& cli);
    void    writeCgi(Client& cli);

    void new_client(int fd, int port);
    void remove_client(int fd);
    void remove_all_clients();

    static void closeFd(int& fd);

    const ConfigParser& config;

private:
    int                                    _server_fd;
    int                                    _epoll_fd;
    sockaddr_in                            _server_address;
    std::map<int, int>                     _listen_ports;
    std::vector<std::pair<uint32_t, int> > _bound_addrs;
    std::map<int, Client*>                 _client_map;
    std::map<int, int>                     _cgi_map;
    std::vector<pid_t>                     _zombies;
    std::map<std::string, SessionData>     _sessions;
    unsigned long                          _next_session_id;
    epoll_event                            _events[MAX_CLIENT_AMOUNT];
    timespec                               _last_sweep;

    void timeoutMonitor(time_t now);
    void process_input_buffer(Client& cli);
    void handle_request(Client& cli);
    void serve_target(Client& cli, ResourceType type, const LocationBlock* loc);
    void serve_directory(Client& cli, const std::string& targetPath, const LocationBlock* loc);
    void serve_static_file(Client& cli, const std::string& targetPath);
    void serve_Cgi(Client& cli);
    void handlePost(Client& cli, const LocationBlock* loc);
    void handleDelete(Client& cli);
    void handlePlainPost(Client& cli);
    void handleSession(Client& cli);

    bool cgiAddToEpoll(const int& client_fd, const int& pipe_fd, uint32_t events);
    void cgi_check_child_exit(Client& cli);
    void cgiCheckTimeout(Client& cli);
    void cgiComplete(Client& cli);

    // Owns sockets / epoll fd and holds a reference: not default-constructible
    // / copyable (declared, not defined)
    Server();
    Server(const Server& other);
    Server& operator=(const Server& other);
};

timespec timestamp();
bool     set_nonblocking(const int& fd);
uint32_t ipv4ToNetworkOrder(const std::string& ip);

#endif
