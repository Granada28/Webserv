/* ************************************************************************** */
/*                                                                            */
/*                                                        :::      ::::::::   */
/*   Client.hpp                                         :+:      :+:    :+:   */
/*                                                    +:+ +:+         +:+     */
/*   By: tanschpe <tanschpe@student.42wolfsburg.    +#+  +:+       +#+        */
/*                                                +#+#+#+#+#+   +#+           */
/*   Created: 2026/08/23 11:47:39 by tanschpe          #+#    #+#             */
/*   Updated: 2026/09/29 20:25:56 by tanschpe         ###   ########.fr       */
/*                                                                            */
/* ************************************************************************** */

#ifndef CLIENT_HPP
# define CLIENT_HPP



#include <string>
#include <ctime>
#include <sys/wait.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <cerrno>
#include <errno.h>

#include "tempMono.hpp"
#include "HttpParser.hpp"
#include "ConfigParser.hpp"
#include "Responder.hpp"
#include "Cgi.hpp"

# define CLIENT_BUFFER_SIZE 4096

// struct Response;
// class Responder;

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

	HttpParser			parser;
	Responder			respond;

	int					_client_fd;
    const int&           epoll_fd; // For registering CGI stdout with epoll
	bool				keep_alive;
	// std::ifstream		_client_stream;
	
	char				out_buffer[CLIENT_BUFFER_SIZE];
	std::string			_input_buffer;
	std::string			_output_buffer;
	
	ClientState			_state;
	timespec			_last_activity;
    Response            response;

    // -------------------------
    // Responding
    // -------------------------

    void sendErrorResponse(int statusCode);
    //void Client::sendResponse(int statusCode);
    void create_cgi_response();

	// -------------------------
    // Request / routing
    // -------------------------
    
    bool virtual_hosting();
    bool get_target_path(const LocationBlock* loc);
	bool is_method_allowed(const LocationBlock* loc, const std::string& method);
	void inspect_target(const LocationBlock* loc, const std::string& target_path);
	void static_or_cgi(const LocationBlock* loc);

	// -------------------------
    // CGI
    // -------------------------
    void    runCgi(std::map<int, Client>& _client_map);
    void    writeCgi( std::map<int, Client>& _client_map);
    void    readCgi(std::map<int, Client>& _client_map);
    void    readCgi_child_finished(int status);
    void    closeCgiWritePipe();
    void    readCgi_eof_reached(std::map<int, Client>& _client_map);
	
	// -------------------------
    // Accessors
    // -------------------------

    ResourceType            getResourceType() const { return _type; }
    std::string             targetPath() const { return _targetPath; }
    int                     statusCode() const { return _statusCode; }

    const ServerBlock&      getServerBlock() const {return *_serverBlock;}
    HttpParser&             getParser() {return parser;}
    const                   HttpParser& getParser() const {return parser;}
    CgiProcess&             getCgiProcess() {return _cgi;}
    const CgiProcess&       getCgiProcess() const {return _cgi;}
    int                     getServerPort() const {return _server_port;}

private:
    //int           _client_fd;
    int             _server_port;

    std::string     _targetPath;
    int             _statusCode;
    ResourceType    _type;

    CgiProcess          _cgi;
    const ServerBlock*  _serverBlock;
    const ConfigParser& _config;
};
#endif