/* ************************************************************************** */
/*                                                                            */
/*                                                        :::      ::::::::   */
/*   Server.cpp                                         :+:      :+:    :+:   */
/*                                                    +:+ +:+         +:+     */
/*   By: tanschpe <tanschpe@student.42wolfsburg.    +#+  +:+       +#+        */
/*                                                +#+#+#+#+#+   +#+           */
/*   Created: 2026/08/17 13:39:09 by tanschpe          #+#    #+#             */
/*   Updated: 2026/08/17 16:15:40 by tanschpe         ###   ########.fr       */
/*                                                                            */
/* ************************************************************************** */


#include "Server.hpp"

Server::Server() : _server_fd(-1), _server_address()
{
	
}

Server::Server(const sockaddr_in& config) : _server_fd(-1), _server_address(config)
{
	//here I create the actual server socket
	_server_fd = socket(AF_INET, SOCK_STREAM, 0);
	if (_server_fd == -1)
	{
		std::cerr << "Socket went wrong" << std::endl;
	}
}

Server::~Server()
{
	if (_server_fd != -1)
	{
		close(_server_fd);
	}
}

bool	Server::createServer()
{
	//reusability of the socket, so you can just restart it fast without waiting and then binding to server
	int opt = 1;
	setsockopt(_server_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));
	if (bind(_server_fd, (struct sockaddr*)&_server_address, sizeof(_server_address)) == -1)
	{
		std::cerr << "Bind went wrong" << std::endl;
		return (false);
	}
	//listening in the server socket
	//from here on out the server is waiting for a connection to come in,
	if (listen (_server_fd, 5) != 0)
	{
		std::cerr << "Listen went wrong" << std::endl;
		return (false);
	}
	return (true);
}

bool	Server::connectClient()
{
	//testing failed fd
	// close (_server_fd);
	if (true)
	{
		int client_fd = accept (this->_server_fd, NULL, NULL);
		if (client_fd == -1)
		{
			std::cerr << "Server-connectClient: Could not accept connection" << std::endl;
			goto Error;
		}
		char buf[4096] = {0};
		if (recv(client_fd, buf, sizeof(buf), 0) == -1)
		{
			std::cerr << "Server-connectClient: Could not receive data from client" << std::endl;
			goto Error;
		}
		std::cout << "Server-connectClient: Idk what this is going to be\n" << buf << std::endl;
		if (send(client_fd, TEST_RESPONSE, strlen(TEST_RESPONSE), 0) == -1)
		{
			std::cerr << "Server-connectClient: Could not send";
			goto Error;
		}
		std::ifstream test_stream;
		test_stream.open(TEST_FILE, std::ifstream::in);
		for (std::string buf; std::getline(test_stream, buf, '\n');)
		{
			send(client_fd, buf.c_str(), strlen(buf.c_str()), 0);
		}
		close (client_fd);
		return (std::cout << "returning true" << std::endl ,true);
	}
	Error:
	close (_server_fd);
	return (std::cout << "returning false" << std::endl ,false);
}
