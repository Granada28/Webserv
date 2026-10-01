
#ifndef CLIENT_HPP
#define CLIENT_HPP

#include <string>
#include <ctime>
#include <sys/wait.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <cerrno>
#include <errno.h>

#include "HttpParser.hpp"
#include "Config.hpp"
#include "cgi_files/Cgi.hpp"

#define CLIENT_BUFFER_SIZE 4096

void serve_target(Client& cli); //will belong to Server Class, but for testing it is here, inside important.cpp

enum ClientState
{
    WAITING_FOR_REQUEST,
    SENDING_RESPONSE,
    CONNECTION_CLOSED
};

enum CgiEnum
{
    CGI_RUNNING,
    CGI_WAITING_CHILD_EXIT,
    CGI_COMPLETED,
    CGI_ERROR
};

struct Response {
    std::string                         statusCode;
    std::string                         statusMessage;
    std::map<std::string, std::string>  headers;
    std::string                         body;
    
    // Wire transmission state
    std::string                 raw_response;   // Full serialized headers + body
    size_t                      bytes_sent;   // Tracks partial send() progress
    bool                        is_ready;     // Set to true when ready to watch EPOLLOUT
    bool                        is_complete;  // Set to true when bytes_sent == raw_buffer.size()

    Response() 
        : bytes_sent(0), is_ready(false), is_complete(false) {}

    void serialize();

    void reset();
    
    static std::string getHttpStatusMessage(int statusCode);
};


class Client
{
public:
    Client(int fd, int port, const Config& config);
    //~Client();
    
    ClientState state;
    bool        keep_alive;
    char        buffer[CLIENT_BUFFER_SIZE];
    
    std::string input_buffer;
    std::string output_buffer;
    
    timespec last_activity;

    Response response;
    // -------------------------
    // Responding
    // -------------------------

    void sendErrorResponse(int statusCode);
    //void Client::sendResponse(int statusCode);
    void handle_cgi_response();
    
    // -------------------------
    // Request / routing
    // -------------------------
    
    bool virtual_hosting();
    bool get_target_path(const LocationBlock* loc);
	bool is_method_allowed(const LocationBlock* loc);
	void resolve_target(const LocationBlock* loc, const std::string& target_path);
	int	checkCgiRequest(const LocationBlock* loc);
    //void process(); //could be part of CLient, but for now ok, lives in HttpParser

    // -------------------------
    // CGI
    // -------------------------

    void    runCgi();
    void    writeCgi();
    void    readCgi();
    void    cgi_completion(int status);
    void    closeCgiWritePipe();

    // -------------------------
    // Accessors
    // -------------------------

    ResourceType getResourceType() const { return _type; }
    std::string targetPath() const { return _targetPath; }
    int statusCode() const { return _statusCode; }

    const ServerBlock& getServerBlock() const {return *_serverBlock;}
    HttpParser& getParser() {return _parser;}
    const HttpParser& getParser() const {return _parser;}
    CgiProcess& getCgiProcess() {return _cgi;}
    const CgiProcess&getCgiProcess() const {return _cgi;}
    int getServerPort() const {return _server_port;}

private:
    HttpParser      _parser;
    int             _client_fd;
    int             _server_port;

    std::string     _targetPath;
    int             _statusCode;
    ResourceType    _type;

    CgiProcess         _cgi;
    const ServerBlock* _serverBlock;
    const Config&      _config;
};

#endif
