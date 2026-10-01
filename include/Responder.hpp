/* ************************************************************************** */
/*                                                                            */
/*                                                        :::      ::::::::   */
/*   Responder.hpp                                      :+:      :+:    :+:   */
/*                                                    +:+ +:+         +:+     */
/*   By: tanschpe <tanschpe@student.42wolfsburg.    +#+  +:+       +#+        */
/*                                                +#+#+#+#+#+   +#+           */
/*   Created: 2026/09/21 18:24:02 by tanschpe          #+#    #+#             */
/*   Updated: 2026/09/30 14:35:34 by tanschpe         ###   ########.fr       */
/*                                                                            */
/* ************************************************************************** */

#ifndef RESPONDER_HPP
# define RESPONDER_HPP

#include "tempMono.hpp"
#include "HttpParser.hpp"

#define MAX_FILE_BUFFER 1000000 //make it whatever 1 mb will be

// class Client;

class Responder
{
	public:
	Responder();
	// Responder(const Responder &other);
	// Responder &operator=(const Responder &other);
	// ~Responder();
		bool send_response(HttpRequest& req);
	private:
		// Client		&owner;
	
		int			_http_status;
		std::string _http_time;
		std::string _content_length;
		std::vector<char> _body_buffer;
	
		inline std::string make_http_time();
		inline std::string reasoner(int status);
		bool buffer_request_file(std::string path);

		inline bool make_response();
};

#endif