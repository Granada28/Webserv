/* ************************************************************************** */
/*                                                                            */
/*                                                        :::      ::::::::   */
/*   Client.hpp                                         :+:      :+:    :+:   */
/*                                                    +:+ +:+         +:+     */
/*   By: jpaselt <jpaselt@student.42.fr>            +#+  +:+       +#+        */
/*                                                +#+#+#+#+#+   +#+           */
/*   Created: 2026/08/23 11:47:39 by tanschpe          #+#    #+#             */
/*   Updated: 2026/11/03 16:39:05 by jpaselt          ###   ########.fr       */
/*                                                                            */
/* ************************************************************************** */

#ifndef CLIENT_HPP
# define CLIENT_HPP

#include <string>
#include <ctime>
#include <sys/wait.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <errno.h>

#include "tempMono.hpp"
#include "HttpParser.hpp"
#include "ConfigParser.hpp"
#include "Responder.hpp"
#include "Cgi.hpp"

# define CLIENT_BUFFER_SIZE 65536

enum ClientState
{
	WAITING_FOR_REQUEST,
	SENDING_RESPONSE,
	CONNECTION_CLOSED
};

class Client
{
public:
	Client(int fd, const int& epoll_fd, int port, const ConfigParser& config);
	// 1. Copy Constructor
    // Client(const Client& other);

    // // 2. Copy Assignment Operator
    // Client& operator=(const Client& other);

    // // 3. Destructor
    // ~Client();
	
	HttpParser			parser;
	Responder			respond;
	size_t				_bytes_sent;
	size_t				_bytes_to_send;

	int					_client_fd;
    const int&          epoll_fd; // reference to the epoll fd in Server, needed for epoll_ctl in cgiAddToEpoll
	bool                keep_alive;
    bool                discard_request_body;
	// need IP address for builing envMap for CGI
	
	char				out_buffer[CLIENT_BUFFER_SIZE];
	std::string			_input_buffer;
	std::string			_output_buffer;
	
	ClientState			_state;
	timespec			_last_activity;
    Response            response;
    CgiProcess          cgi;

    // -------------------------
    // Responding
    // -------------------------

    void sendErrorResponse(int statusCode);
    void sendRedirect(int code, const std::string& location);
    bool cgiCreateResponse();
    bool registerEpoll(uint32_t event);
    bool mute_socket();
	void resetAfterResponding();

	// -------------------------
    // Request / routing
    // -------------------------
    
    bool virtual_hosting();
    bool get_target_path(const LocationBlock* loc);
	bool is_method_allowed(const LocationBlock* loc, const std::string& method);
	void inspect_target(const LocationBlock* loc, const std::string& target_path);
	void static_or_cgi(const LocationBlock* loc);
	
    //Cgi 
    void buildEnvMap();
    void cgiFail(int status, std::map<int, int>& cgi_client_map);
    void cgiUnregisterFd(int& fd, std::map<int, int>& cgi_client_map);
	
	// -------------------------
    // Accessors
    // -------------------------

    ResourceType            getResourceType() const { return _type; }
    std::string             targetPath() const { return _targetPath; }
    int                     statusCode() const { return _statusCode; }
    int&                    statusCode(){ return _statusCode; }

    const ServerBlock&      getServerBlock() const {return *_serverBlock;}
    HttpParser&             getParser() {return parser;}
    const                   HttpParser& getParser() const {return parser;}
    int                     getServerPort() const {return _server_port;}
    //const int&              getClientFd() const {return _client_fd;} //need this if client fd is private

private:
    //int           _client_fd;
    int             _server_port;

    std::string     _targetPath;
    int             _statusCode;
    ResourceType    _type;

    const ServerBlock*  _serverBlock;
    const ConfigParser& _config;

	Client(const Client& other);
    Client& operator=(const Client& other);
};
#endif