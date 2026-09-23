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
  int         parent_out;     // Write end: send body to CGI stdin (-1 if closed/unused)
  int         parent_in;      // Read end: read output from CGI stdout (-1 if closed)
  
  std::string body_to_write;  // HTTP Request payload to be send to Script stdin if POST request
  size_t      bytes_written;  // Progress counter for non-blocking writes
  
  timespec    start_time;     // For enforcing CGI execution timeouts (504)
  bool        is_active;      // probably useless Quick flag to check if CGI is currently running

// Resolved paths for execution (I test them while Routing when I check if it is a cgi request)
  std::string script_path;// = "/Users/Schule/Desktop/Webserv/Judith_CGI_Test/calc.py";
  std::string interpreter_path;// = "/usr/bin/python3";

  std::string raw_output;     // Raw data collected from CGI stdout
  CgiResponse cgi_response;
  CgiState() : pid(-1), parent_out(-1), parent_in(-1), bytes_written(0), is_active(false), script_path(""), interpreter_path(""){}
};

struct Client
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

	//Judith:
	CgiState			cgiState;
	HttpResponse		HttpResponse;
	const ServerBlock*	serverBlock; //setup while parsing HttpRequest
	const Config& config;

	Client(int fd, int port, const Config& ConfigFile)
        : _client_fd(fd),
          _server_port(port),
          config(ConfigFile),
          keep_alive(true),
          serverBlock(NULL)			//NGINX always assigns a default server block to every listening socket at configuration compile/start time.
    {
        _buffer[0] = '\0';
    }

  bool virtual_hosting();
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