/* ************************************************************************** */
/*                                                                            */
/*                                                        :::      ::::::::   */
/*   Client.hpp                                         :+:      :+:    :+:   */
/*                                                    +:+ +:+         +:+     */
/*   By: tanschpe <tanschpe@student.42wolfsburg.    +#+  +:+       +#+        */
/*                                                +#+#+#+#+#+   +#+           */
/*   Created: 2026/08/23 11:47:39 by tanschpe          #+#    #+#             */
/*   Updated: 2026/09/14 14:02:16 by tanschpe         ###   ########.fr       */
/*                                                                            */
/* ************************************************************************** */

#ifndef CLIENT_HPP
#define CLIENT_HPP

#include <string>
#include <ctime>
#include <sys/types.h>
#include <sys/stat.h>

#include "HttpParser.hpp"
#include "Config.hpp"
#include "Cgi.hpp"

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
	HttpParser			parser;
	int					_client_fd;
	int                 _server_port; // stored at accept()
	bool				keep_alive;
	// std::ifstream		_client_stream;
	
	char				_buffer[CLIENT_BUFFER_SIZE];
	std::string			_input_buffer;
	std::string			_output_buffer;
	
	ClientState			_state;
	timespec			_last_activity;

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

	// -------------------------
    // Accessors
    // -------------------------

    ResourceType getResourceType() const { return _type; }
    std::string targetPath() const { return _targetPath; }
    int statusCode() const { return _statusCode; }

    const ServerBlock& getServerBlock() const {return *_serverBlock;}
    HttpParser& getParser() {return _parser;}
    CgiState& getCgiState() {return _cgi;}
    const CgiState&getCgiState() const {return _cgi;}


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

// class Client
// {
// 	public:
// 		// void*	get_buffer(){return(_buffer->data());};
// 		void*	get_buffer(){return(&_buffer);};
// 		HttpParser			parser;
// 		int					_client_fd;
// 		char				_buffer[CLIENT_BUFFER_SIZE];
// 		std::ifstream		_client_stream;
// 	private:
// 		// std::vector<char>	_buffer[CLIENT_BUFFER_SIZE];
// };

#endif