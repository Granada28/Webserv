#ifndef CLIENT_HPP
#define CLIENT_HPP

#include <ctime>
#include <errno.h>
#include <string>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/wait.h>

#include "Cgi.hpp"
#include "ConfigParser.hpp"
#include "HttpParser.hpp"
#include "Responder.hpp"
#include "tempMono.hpp"

#define CLIENT_BUFFER_SIZE 65536

class Client
{
public:
    Client(int fd, const int& epoll_fd, int port, const ConfigParser& config);

    HttpParser          parser;
    size_t              _bytes_sent;
    size_t              _bytes_to_send;
    int                 _client_fd;
    const int&          epoll_fd;
    bool                keep_alive;
    bool                discard_request_body;
    timespec            _last_activity;
    Response            response;
    CgiProcess          cgi;

    void                sendErrorResponse(int statusCode);
    void                sendRedirect(int code, const std::string& location);
    void                applySessionCookies(const std::string& targetPath);
    bool                cgiCreateResponse();
    bool                registerEpoll(uint32_t event);
    bool                mute_socket();
    void                resetAfterResponding();

    bool                virtual_hosting();
    bool                get_target_path(const LocationBlock* loc);
    bool                is_method_allowed(const LocationBlock* loc, const std::string& method);
    void                inspect_target(const LocationBlock* loc, const std::string& target_path);
    bool                check_cgi(const LocationBlock* loc);

    void                buildEnvMap();
    void                cgiFail(int status, std::map<int, int>& cgi_client_map);
    void                cgiUnregisterFd(int& fd, std::map<int, int>& cgi_client_map);
    void                cgiKillProcess(Client& cli);
    bool                checkextension(const std::string& path, const std::string& ext);

    ResourceType        getResourceType() const { return _type; }
    std::string         targetPath() const { return _targetPath; }
    int                 statusCode() const { return _statusCode; }
    const ServerBlock&  getServerBlock() const { return *_serverBlock; }
    HttpParser&         getParser() { return parser; }
    const HttpParser&   getParser() const { return parser; }
    int                 getServerPort() const { return _server_port; }

private:
    int                 _server_port;
    std::string         _targetPath;
    int                 _statusCode;
    ResourceType        _type;
    const ServerBlock*  _serverBlock;
    const ConfigParser& _config;

    Client(const Client& other);
    Client& operator=(const Client& other);
};

#endif
