/* ************************************************************************** */
/*                                                                            */
/*                                                        :::      ::::::::   */
/*   Server.cpp                                         :+:      :+:    :+:   */
/*                                                    +:+ +:+         +:+     */
/*   By: tanschpe <tanschpe@student.42wolfsburg.    +#+  +:+       +#+        */
/*                                                +#+#+#+#+#+   +#+           */
/*   Created: 2026/08/17 13:39:09 by tanschpe          #+#    #+#             */
/*   Updated: 2026/09/04 09:45:59 by tanschpe         ###   ########.fr       */
/*                                                                            */
/* ************************************************************************** */


#include "Server.hpp"
// #include "Client.hpp"

//socket
//bind
//listen
//epoll create
//epoll wait
// if (man_interrupt == false)
// {
// 	//here I create the actual server socket
// 	int server_fd = socket(AF_INET, SOCK_STREAM, 0);
// 	if (server_fd == -1)
// 	{
// 		std::cerr << "Socket went wrong" << std::endl;
// 		return (false);
// 	}
// 	//reusability of the socket, so you can just restart it fast without waiting and then binding to server
// 	int opt = 1;
// 	setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));
// 	if (bind(server_fd, (struct sockaddr*)&server_address, sizeof(server_address)) == -1)
// 	{
// 		std::cerr << "Bind went wrong" << std::endl;
// 		return (false);
// 	}
// 	//listening in the server socket
// 	//from here on out the server is waiting for a connection to come in,
// 	if (listen (server_fd, 5) != 0)
// 	{
// 		std::cerr << "Listen went wrong" << std::endl;
// 		return (false);
// 	}
// 	//this creates the actual socket to the specific client
// 	//I still need to make all of this loop
// 	int client_fd = accept (server_fd, NULL, NULL);
// 	char buf[4096] = {0};
// 	recv(client_fd, buf, sizeof(buf), 0);
// 	std::cout << "Idk what this is going to be\n" << buf << std::endl;
// 	send(client_fd, TEST_RESPONSE, strlen(TEST_RESPONSE), 0);
	
// 	std::ifstream test_stream;
// 	test_stream.open(TEST_FILE, std::ifstream::in);
// 	for (std::string buf; std::getline(test_stream, buf, '\n');)
// 	{
// 		send(client_fd, buf.c_str(), strlen(buf.c_str()), 0);
// 	}
// 	close (server_fd);
// 	close (client_fd);
// }

// bool server_test(Server& server)
// {
// 	//this is basically just the truct for server "configuration"
// 	// sockaddr_in	server_address;
// 	// server_address.sin_family = AF_INET;
// 	// server_address.sin_port = htons(TEST_PORT);
// 	// server_address.sin_addr.s_addr = inet_addr(TEST_ADDR);
	
// 	// Server server(server_address);

// 	if (man_interrupt == false)
// 	{
// 		if (server.createServer() != true)
// 		{
// 			return (false);
// 		}
// 		server.epollTest();
// 		// if (server.connectClient() != true)
// 		// {
// 		// 	return (false);
// 		// }
// 	}
// 	return (true);
// }


// bool	Server::connectClient()
// {
// 	//testing failed fd
// 	// close (_server_fd);
// 	int client_fd = -1;
	
// 	if (true)
// 	{
// 		client_fd = accept (this->_server_fd, NULL, NULL);
// 		if (client_fd == -1)
// 		{
// 			std::cerr << "Server-connectClient: Could not accept connection" << std::endl;
// 			goto Error;
// 		}
// 		char buf[4096] = {0};
// 		if (recv(client_fd, buf, sizeof(buf), 0) == -1)
// 		{
// 			std::cerr << "Server-connectClient: Could not receive data from client" << std::endl;
// 			goto Error;
// 		}
// 		std::cout << "Server-connectClient: Idk what this is going to be\n" << buf << std::endl;
// 		if (send(client_fd, TEST_RESPONSE, strlen(TEST_RESPONSE), 0) == -1)
// 		{
// 			std::cerr << "Server-connectClient: Could not send";
// 			goto Error;
// 		}
// 		std::ifstream test_stream;
// 		test_stream.open(TEST_FILE, std::ifstream::in);
// 		if (test_stream.good() != true)
// 		{
// 			std::cerr << "Server-connectClient: Could not open stream" << std::endl;
// 			goto Error;
// 		}
// 		for (std::string buf; std::getline(test_stream, buf, '\n');)
// 		{
// 			if (send(client_fd, buf.c_str(), strlen(buf.c_str()), 0) == -1)
// 			{
// 				std::cerr << "Server-connectClient: Could not send";
// 				test_stream.close();
// 				goto Error;
// 			}
// 		}
// 		test_stream.close();
// 		close (client_fd);
// 		return (true);
// 	}
// 	Error:
// 	if (client_fd != -1)
// 	{
// 		close (client_fd);
// 	}
// 	return (false);
// }


Server::Server() : _server_fd(-1), _epoll_fd(-1), _server_address()
{
	
}

Server::Server(const sockaddr_in& config) : _server_fd(-1), _epoll_fd(-1), _server_address(config)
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
	if (_epoll_fd != -1)
	{
		close (_epoll_fd);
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
	if (listen (_server_fd, MAX_CLIENT_AMOUNT) != 0)
	{
		std::cerr << "Listen went wrong" << std::endl;
		return (false);
	}
	fcntl(_server_fd, F_SETFL, O_NONBLOCK);
	return (true);
}

bool Server::epollSetup()
{
	this->_epoll_fd = epoll_create1(0);
	
	epoll_event server_event;
	server_event.events = EPOLLIN;
	server_event.data.fd = _server_fd;
	if (epoll_ctl(_epoll_fd, EPOLL_CTL_ADD, _server_fd, &server_event) == -1 || this->_epoll_fd == -1)
		return (false);
	return (true);
}

int Server::acceptClient()
{
	int client_fd = accept(this->_server_fd, NULL, NULL);
	if (client_fd == -1)
		return (-1);
	if (fcntl(client_fd, F_SETFL, O_NONBLOCK) == -1)
	{
		close (client_fd);
		client_fd = -1;
		return (client_fd);
	}
	epoll_event event;
	event.events = EPOLLIN;
	event.data.fd = client_fd;
	if (epoll_ctl(_epoll_fd, EPOLL_CTL_ADD, client_fd, &event) == -1)
	{
		close (client_fd);
		client_fd = -1;
	}
	return client_fd;
}

void Server::handleClient(int fd)
{
	// Client test_client;
	char buf[4096] = {0};
	ssize_t rval = recv(fd, buf, sizeof(buf) - 1, 0);
	// ssize_t rval = recv(fd, test_client._buffer, sizeof(test_client._buffer) - 1, 0);
	std::cout << buf << std::endl;

	if (rval <= 0)
	{
		epoll_ctl(_epoll_fd, EPOLL_CTL_DEL, fd, NULL);
		close (fd);
		return ;
	}
	std::cout << buf << std::endl;
	if (send(fd, TEST_RESPONSE, strlen(TEST_RESPONSE), 0) == -1)
	{
		// epoll_ctl(_epoll_fd, EPOLL_CTL_DEL, fd, NULL);
		// close (fd);
		return ;
	}
	std::ifstream test_stream;
	test_stream.open(TEST_FILE, std::ifstream::in);
	if (test_stream.good() != true)
	{
		std::cerr << "Server-handleClient: Could not open stream" << std::endl;
			return ;
	}
	for (std::string buf; std::getline(test_stream, buf, '\n');)
	{
		if (send(fd, buf.c_str(), strlen(buf.c_str()), 0) == -1)
		{
			std::cerr << "Server-handleClient: Could not send";
			epoll_ctl(_epoll_fd, EPOLL_CTL_DEL, fd, NULL);
			test_stream.close();
			close (fd);
			return ;
		}
	}
	epoll_ctl(_epoll_fd, EPOLL_CTL_DEL, fd, NULL);
	test_stream.close();
	close (fd);
}

bool Server::epollTest()
{
	epoll_event events[MAX_CLIENT_AMOUNT];
	// int i = 0;
	if(man_interrupt == false)
	{
		int n = epoll_wait(_epoll_fd, events, MAX_CLIENT_AMOUNT, -1);
		std::cout << n << std::endl;
		for (int i = 0; i < n; i++)
		{
			int fd = events[i].data.fd;
			if (fd == _server_fd)
			{
				fd = this->acceptClient();
			}
			else
			{
				std::cout << "Sent Test Respose" << std::endl;
				this->handleClient(fd);
			}
		}
	}
	return true;
}
