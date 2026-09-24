
#ifndef CLIENT_HPP
#define CLIENT_HPP

#include <string>
#include <ctime>
#include <sys/types.h>
#include <sys/stat.h>

#include "HttpParser.hpp"
#include "Config.hpp"
#include "cgi_files/Cgi.hpp"

#define CLIENT_BUFFER_SIZE 4096

void serve_target(Client& cli); //will belong to Server Class, but for testing it is here, inside important.cpp

enum ClientState
{
    WAITING_FOR_REQUEST,
    CGI_WRITING,
    CGI_READING,
    SENDING_RESPONSE,
    CONNECTION_CLOSED
};



class Client
{
public:
    Client(int fd, int port, const Config& config);

    //~Client();



    // -------------------------
    // Main connection handling
    // -------------------------

    void process();

    // -------------------------
    // Request / routing
    // -------------------------

    bool virtual_hosting();
    bool get_target_path(const LocationBlock* loc);
	bool is_method_allowed(const LocationBlock* loc);
	void resolve_target(const LocationBlock* loc, const std::string& target_path);
	int	checkCgiRequest(const LocationBlock* loc);

    // -------------------------
    // CGI
    // -------------------------

    void    runCgi();
    void    writeCgi();
    void    readCgi();


    //int validateCgiFiles();


    // -------------------------
    // Accessors
    // -------------------------

    // int fd() const;
    // int serverPort() const;
    // HttpParser& parser();
    // const HttpParser& parser() const;
    // CgiState& cgi();
    // const CgiState& cgi() const;
    // const ServerBlock* serverBlock() const;
    // const Config& config() const;


    ResourceType getResourceType() const { return _type; }
    std::string targetPath() const { return _targetPath; }
    int statusCode() const { return _statusCode; }

    const ServerBlock& getServerBlock() const {return *_serverBlock;}
    HttpParser& getParser() {return _parser;}
    CgiState& getCgiState() {return _cgi;}
    const CgiState&getCgiState() const {return _cgi;}
    // -------------------------
    // Public state
    // -------------------------

    ClientState state;
    bool        keep_alive;
    char        buffer[CLIENT_BUFFER_SIZE];

    std::string input_buffer;
    std::string output_buffer;

    timespec last_activity;

private:
    HttpParser      _parser;
    int             _client_fd;
    int             _server_port;

    std::string     _targetPath;
    int             _statusCode;
    ResourceType    _type;

    CgiState            _cgi;
    const ServerBlock* _serverBlock;
    const Config&       _config;
};

#endif
