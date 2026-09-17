/* ************************************************************************** */
/*                                                                            */
/*                                                        :::      ::::::::   */
/*   Server.cpp                                         :+:      :+:    :+:   */
/*                                                    +:+ +:+         +:+     */
/*   By: tanschpe <tanschpe@student.42wolfsburg.    +#+  +:+       +#+        */
/*                                                +#+#+#+#+#+   +#+           */
/*   Created: 2026/08/17 13:39:09 by tanschpe          #+#    #+#             */
/*   Updated: 2026/09/14 16:41:10 by tanschpe         ###   ########.fr       */
/*                                                                            */
/* ************************************************************************** */


#include "Server.hpp"
#include "cgi.hpp"
// #include "Client.hpp"

/**
 * @brief Util function that returns "timespec" struct with safe to use time unlike gettimeofday()
*/
static timespec timestamp()
{
	timespec	ts;

	if (clock_gettime(CLOCK_MONOTONIC, &ts) == -1)
		throw std::runtime_error("Clock gettime error in timestamp()");
	else
		return (ts);
}

/**
 * @brief in Progress, plan is for it to be an easy insertion function for a new client
 */
// , Client& client
void Server::new_client(int fd)
{
	Client new_cli;

	new_cli._client_fd = fd;
	if (fd != -1)
	{
		// _client_map[fd] = client;
		_client_map.insert(std::make_pair(fd, new_cli));
	}
}

/**
 * @brief in Progress, plan is for it to be an easy deletion function for a client
 */
void Server::remove_client(int fd)
{
	if (fd != -1)
	{
		epoll_ctl(_epoll_fd, EPOLL_CTL_DEL, fd, NULL);
		close (_client_map[fd]._client_fd);
		_client_map.erase(fd);
		fd = -1;
	}
}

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
	Client new_Cli;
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
	new_client(client_fd);
	return client_fd;
}

//Judiths respond Version. 
//In general we need routing, where we also check for CGI
bool Server::respond(Client& cli, int fd)
{
	HttpRequest request = cli.parser.request();
	ServerBlock ServerBlock = cli.ServerBlock;
	LocationBlock LocationBlock;
	uri_

	//maybe do 1,2,3,4 while parsing the HTTP Reuqest!

	// 1. Routing. Check Uri path against servers{} location blocks in config file
		locationBlock = findLocationBlock(ServerBlock, ) 
	// 2. Check if request method is allowed in the block
	// 3. Create actual Filepath using root + URI path
		std::string fullPath = root(from config file) + cli.parser.req_.uri.path; //full path to file on disk
	/* 4. Check if the Filepath matches an existing file
		- check for file or directory
		-> if its a directory: exit and handle directory!*\
	
	// ---- At this point its true: The requested File exists!

	/* 5. Extension Matching: CGI Check!
		-- check for .py
		-> if `cgi: exit and handle CGI request*/

	if (CgiHandler::isCgiRequest(cli.parser.req_.uri.path)) //check uri extension for .py
	{
    	// Lookup the interpreter configured for this location block (e.g., from location.cgi_pass)
        std::string interpreterPath = locationBlock.getCgiInterpreter(".py");
		
		CgiHandler::validateCgiFiles(fullpath, cli);
		CgiHandler::startProcess(request, cli); // this fills cli with CGI infos especially the fds
		
		//std::map<int, Client*> _client_map; is general epoll map
		//its possible to distinguish pipe and Socket fds because fd is stored inside Cli Struct, which stores info abput fd
		// Register the new CGI pipe file descriptors with epoll
		if (cli->cgi.parent_out != -1) { //Only true if POST Request/ a body to send to pipe
			_client_map[cli->cgi.parent_out] = cli;
			addToEpoll(cli->cgi.parent_out, EPOLLOUT);
		}
		_client_map[cli->cgi.parent_in] = cli; //always need to listen to scripts output
		addToEpoll(cli->cgi.parent_in, EPOLLIN);

		//to discuss if the Clients Socket fd should be muted while waiting on CGI to finish

    	return true;
	}
	
	// ---- At this point its true: The request is Static, non CGI

	/* 6. Execute Static path
		- Serve the Static file
		- (always a GET request bytheway)*/
	
}


//Timo respond version:
bool Server::respond(Client& cli, int fd)
{
	if (send(fd, TEST_RESPONSE, strlen(TEST_RESPONSE), 0) == -1)
	{
		// remove_client(fd);
		return false;
	}
	std::ifstream test_stream;
	test_stream.open(TEST_FILE, std::ifstream::in);
	if (test_stream.good() != true)
	{
		std::cerr << "Server-handleClient: Could not open stream" << std::endl;
			return false;
	}
	for (std::string buf; std::getline(test_stream, buf, '\n');)
	{
		if (send(fd, buf.c_str(), strlen(buf.c_str()), 0) == -1)
		{
			std::cerr << "Server-handleClient: Could not send";
			test_stream.close();
			remove_client(fd);
			return false;
		}
	}
	test_stream.close();
	if (cli.keep_alive != true)
	{
		remove_client(fd);
		fd = -1;
	}
	else
	{
		cli._last_activity = timestamp();
	}
	return (true);
}

void Server::handleClient(Client& cli)
{
	// Client test_client;
	int fd = cli._client_fd;

	char buf[4096] = {0};
	ssize_t rval = recv(fd, buf, sizeof(buf) - 1, 0);
	// ssize_t rval = recv(fd, test_client._buffer, sizeof(test_client._buffer) - 1, 0);
	// std::cout << buf << std::endl;
	if (rval <= 0)
	{
		remove_client(fd);
		return ;
	}
	cli.parser.feed(buf, static_cast<size_t>(rval));
	if (cli.parser.is_complete() == true)
	{
		std::cout << "parsing request complete" << std::endl;
		HttpRequest request = cli.parser.request();
		std::cout << "request body" << request.body << std::endl;
		// std::cout << request.content_length << " reqeust method " << request.method << request.version << std::endl;
		std::cout << "Request Method is: " << request.method << " Yeah thats it" << std::endl;
		if (this->respond(cli, fd) == false)
		{
			std::cout << "Something went wrong" << std::endl;
		}
	}
	else if (cli.parser.has_error())
	{
		std::cout << "parsing error" << std::endl;
	}
	else{
		std::cout << "parsing request not done" << std::endl;
	}
	std::cout << buf << std::endl;
}

bool Server::epollLoop()
{
	// Client *clients = this->_clients;
	epoll_event *events = this->_events;
	
	if(man_interrupt == false)
	{
		int n = epoll_wait(_epoll_fd, events, MAX_CLIENT_AMOUNT, -1);
		std::cout << "epollLoop Event:" << n << std::endl;
		//make timeout sweep
		for (int i = 0; i < n; i++)
		{
			int epoll_notified_fd = events[i].data.fd;
			// int fd = events[i].data.fd;
			if (epoll_notified_fd == _server_fd)
			{
				//make proper try catch and throw and make accept client throw in case of error
				this->acceptClient();
			}
			else
			{
				try
				{
					//add more error handling and throw more often in case of errors
					this->handleClient(_client_map[events[i].data.fd]);
				}
				catch(const std::exception& e)
				{
					std::cerr << e.what() << '\n';
					// remove_client(clients[i]);
				}
				std::cout << "epollLoop Sent Test Respose" << std::endl;
			}
		}
		//make function that sweeps every now and then even if there wasnt a timeout, but like in time like 10x or 100x the timeout amount, so it doesnt impact performance too much
	}
	return true;
}
