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

#include "tempMono.hpp"
#include "HttpParser.hpp"
#include "Responder.hpp"

# define CLIENT_BUFFER_SIZE 4096

// class Responder;

enum ClientState
{
	WAITING_FOR_REQUEST,
	// REQUEST_RECEIVED,
	// PROCESSING_REQUEST,
	SENDING_RESPONSE,
	// RESPONSE_SENT,
	CONNECTION_CLOSED
};

struct Client
{
	HttpParser			parser;
	Responder			respond;

	int					_client_fd;
	bool				keep_alive;
	// std::ifstream		_client_stream;
	
	char				_buffer[CLIENT_BUFFER_SIZE];
	std::string			_input_buffer;
	std::string			_output_buffer;
	
	ClientState			_state;
	timespec			_last_activity;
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