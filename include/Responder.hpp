/* ************************************************************************** */
/*                                                                            */
/*                                                        :::      ::::::::   */
/*   Responder.hpp                                      :+:      :+:    :+:   */
/*                                                    +:+ +:+         +:+     */
/*   By: jpaselt <jpaselt@student.42.fr>            +#+  +:+       +#+        */
/*                                                +#+#+#+#+#+   +#+           */
/*   Created: 2026/09/21 18:24:02 by tanschpe          #+#    #+#             */
/*   Updated: 2026/11/03 14:52:03 by jpaselt          ###   ########.fr       */
/*                                                                            */
/* ************************************************************************** */

#ifndef RESPONDER_HPP
# define RESPONDER_HPP

#include "tempMono.hpp"
#include "HttpParser.hpp"

#define MAX_FILE_BUFFER 1000000 //make it whatever 1 mb will be


struct Response {
    std::string                         statusCode;
    std::string                         statusMessage;
    std::map<std::string, std::string>  headers;
    std::string                         body;
    
    // Wire transmission state
    std::string                 raw_response;  // Full serialized headers + body 
    size_t                      bytes_sent;   // Tracks partial send() progress
	bool                        is_ready;     // Set to true when ready to watch EPOLLOUT
    bool                        is_complete;  // Set to true when bytes_sent == raw_buffer.size()


    Response() 
        : bytes_sent(0), is_ready(false), is_complete(false) {}

    void serialize();

    void reset();
    
    static std::string getHttpStatusMessage(int statusCode); //same as reasoner, but static
};

class Responder
{
	public:
	Responder();
	// Responder(const Responder &other);
	// Responder &operator=(const Responder &other);
	// ~Responder();
	private:
	// Client		&owner;
	
	int			_http_status;
	std::string _http_time;
	std::string _content_length;
	std::vector<char> _body_buffer;
	
	inline std::string reasoner(int status);
	bool buffer_request_file(std::string path);
	
	// What about these functions? Obsolet?
	
		//inline std::string make_http_time();
		//bool send_response(HttpRequest& req);
		//inline bool make_response();
};

#endif