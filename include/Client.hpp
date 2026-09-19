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
# define CLIENT_HPP

#include "HttpParser.hpp"
#include "ConfigParser.hpp"

# define CLIENT_BUFFER_SIZE 4096

enum ClientState
{
	WAITING_FOR_REQUEST,
	// REQUEST_RECEIVED,
	// PROCESSING_REQUEST,
	CGI_WRITING,		// Waiting on parent_out to accept POST body
    CGI_READING,		// Waiting on parent_in to finish reading script output
	SENDING_RESPONSE,
	// RESPONSE_SENT,
	CONNECTION_CLOSED
};

//Judith:
struct CgiState
{
    pid_t       pid;
    int         parent_out;        // Write end: send body to CGI stdin (-1 if closed/unused)
    int         parent_in;       // Read end: read output from CGI stdout (-1 if closed)
    
    // std::string body_to_write;	// HTTP Request payload to be send to Script stdin if POST request
    size_t      bytes_written;		// Progress counter for non-blocking writes
    // std::string body_to_read;	// Raw data collected from CGI stdout
    
    timespec    start_time;     // For enforcing CGI execution timeouts (504)
    bool        is_active;      // Quick flag to check if CGI is currently running

	// Resolved paths for execution (I test them while Routing when I check if it is a cgi request)
    std::string script_path;        // Absolute path to the .py/.php file on disk
    std::string interpreter_path;   // Path to binary (e.g. "/usr/bin/python3"), or empty

    CgiState() : pid(-1), parent_out(-1), parent_in(-1), bytes_written(0), is_active(false) {}
};

struct Client
{
	HttpParser			parser;
	int					_client_fd;
	bool				keep_alive;
	// std::ifstream		_client_stream;
	
	char				_buffer[CLIENT_BUFFER_SIZE];
	std::string			_input_buffer;
	std::string			_output_buffer;
	
	ClientState			_state;
	timespec			_last_activity;

	// Judith / Config-layer:
	// Set to NULL on construction; assigned by matchServer() once the
	// HTTP Host: header is known. Never deallocate — owned by Config.
	CgiState				cgiState;
	HttpResponse			_response;
	const ServerBlock*		_server_block;  // NULL until Host: header is parsed
	const LocationBlock*	_location_block; // NULL until URI is routed

	Client()
		: _client_fd(-1)
		, keep_alive(false)
		, _state(WAITING_FOR_REQUEST)
		, _server_block(NULL)
		, _location_block(NULL)
	{}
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