/* ************************************************************************** */
/*                                                                            */
/*                                                        :::      ::::::::   */
/*   Server.cpp                                         :+:      :+:    :+:   */
/*                                                    +:+ +:+         +:+     */
/*   By: tanschpe <tanschpe@student.42wolfsburg.    +#+  +:+       +#+        */
/*                                                +#+#+#+#+#+   +#+           */
/*   Created: 2026/08/17 13:39:09 by tanschpe          #+#    #+#             */
/*   Updated: 2026/09/29 20:24:43 by tanschpe         ###   ########.fr       */
/*                                                                            */
/* ************************************************************************** */


#include "Server.hpp"
#include "Cgi.hpp"
#include "Client.hpp"

bool Server::remove_from_epoll(const int& epoll_fd, const int& fd) {
    if (epoll_fd < 0 || fd < 0) {
        return false;
    }

    // In modern Linux (kernel >= 2.6.9), the event pointer can be NULL for DEL.
    // For maximum compatibility with older kernels, passing a dummy struct is safest.
    struct epoll_event ev;
    std::memset(&ev, 0, sizeof(ev));

    if (epoll_ctl(epoll_fd, EPOLL_CTL_DEL, fd, &ev) == -1) {
        std::cerr << "[ERROR] epoll_ctl(EPOLL_CTL_DEL) failed for fd " << fd 
                  << ": " << std::strerror(errno) << std::endl;
        return false;
    }

    return true;
}

/**
 * @brief Util function that returns "timespec" struct with safe to use time unlike gettimeofday()
*/
timespec timestamp()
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
	if (fd == -1)
        return;
	// Convert the server's port from network byte order back to host int
    int port = ntohs(this->_server_address.sin_port);

	_client_map.insert(std::make_pair(fd, Client(fd, this->_epoll_fd, port, this->config)));
}

/**
 * @brief in Progress, plan is for it to be an easy deletion function for a client
 */
void Server::remove_client(int fd)
{
	std::map<int, Client>::iterator it = _client_map.find(fd);
	if (it == _client_map.end())
		return ;
	if (fd != -1)
	{
		std::cout << "Removing client fd:" << fd << std::endl;
		epoll_ctl(_epoll_fd, EPOLL_CTL_DEL, fd, NULL);
		close (fd);
		_client_map.erase(it);
	}
}

void Server::remove_all_clients()
{
	while(!_client_map.empty())
	{
		std::map<int, Client>::iterator it = _client_map.begin();
		int fd = it->first;
		remove_client(fd);
	}
}

void Server::check_and_rm_stale()
{
	std::map<int, Client>::iterator it = _client_map.begin();
	while(it != _client_map.end())
	{
		int fd = it->first;
		timespec last = it->second._last_activity;
		++it;
		if (timestamp().tv_sec - last.tv_sec > TIMEOUT_SEC)
			remove_client(fd);
	}
	_last_sweep = timestamp();
}

// Server::Server() : _server_fd(-1), _epoll_fd(-1), _server_address(), _last_sweep(timestamp())
// {
	
// }

Server::Server(const sockaddr_in& config, const ConfigParser& configParser) 
		:
		config(configParser),
		_server_fd(-1), 
		_epoll_fd(-1), 
		_server_address(config),
		_last_sweep(timestamp())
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
	int client_fd;
	while (true)
	{
		client_fd = accept(this->_server_fd, NULL, NULL);
		
		if (client_fd == -1){
			// Non-blocking listening sockets break on EAGAIN / EWOULDBLOCK
            if (errno == EAGAIN || errno == EWOULDBLOCK)
				break;
			return(-1);
		}
		std::cout << "[DEBUG] Accepting new client fd:" << client_fd << std::endl;
		// 2. Set client socket to non-blocking
		if (fcntl(client_fd, F_SETFL, O_NONBLOCK) == -1)
		{
			close (client_fd);
			client_fd = -1;
			return (-1);
		}
		epoll_event event;
		std::memset(&event, 0, sizeof(event));
		event.events = EPOLLIN;
		event.data.fd = client_fd;
		if (epoll_ctl(_epoll_fd, EPOLL_CTL_ADD, client_fd, &event) == -1)
		{
			close (client_fd);
			client_fd = -1;
			return (-1);
		}
		new_client(client_fd);
	}
	return client_fd;
}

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
		// fd = -1;
	}
	else
	{
		cli._last_activity = timestamp();
	}
	return (true);
}




bool Server::epollLoop()
{
	epoll_event *events = this->_events;

	if(man_interrupt == false)
	{
		int n = epoll_wait(_epoll_fd, events, MAX_CLIENT_AMOUNT, TIMEOUT_M_SEC);
		std::cout << "epollLoop Event:" << n << std::endl;
		//make timeout sweep
		for (int i = 0; i < n; i++)
		{
			int epoll_notified_fd = events[i].data.fd;
			uint32_t ev_mask = events[i].events;
			
			if (epoll_notified_fd == _server_fd)
			{
				try {
                this->acceptClient();
            	} catch (const std::exception& e) {
                std::cerr << "acceptClient error: " << e.what() << std::endl;
				}
				continue;
            }
			//else //else should not be here, it can be both multipl in one wait wakeup
			
			std::map<int, Client>::iterator it = this->_client_map.find(epoll_notified_fd);
			if (it == this->_client_map.end())
        	{
            	// Socket event fired for an untracked FD (already closed/removed)
            	continue;
        	}

			Client& cli = it->second;

			try
			{
				// Handle disconnect or errors first
				if (ev_mask & (EPOLLERR | EPOLLHUP | EPOLLRDHUP))
				{
					std::cout << "[DEBUG] Disconnect/Error on client fd: " << epoll_notified_fd << std::endl;
					this->remove_client(epoll_notified_fd);
					continue;
				}
				// 1. CLIENT BROWSER SOCKET: Reading HTTP request
				else if (epoll_notified_fd == cli._client_fd && (ev_mask & EPOLLIN))
				{
					std::cout << "[DEBUG] EPOLL IN Triggered for client fd: " << cli._client_fd << std::endl;
					handleClientRead(cli);
				}
				// 2. CLIENT BROWSER SOCKET: Writing HTTP response back to browser
				else if (epoll_notified_fd == cli._client_fd && (ev_mask & EPOLLOUT))
				{
					std::cout << "[DEBUG] EPOLL OUT Triggered for client fd: " << cli._client_fd << std::endl;
					handleClientWrite(cli);
				}
				// 3. CGI STDIN PIPE: Ready to write HTTP request body to CGI script
				else if (epoll_notified_fd == cli.getCgiProcess().cgi_stdin && (ev_mask & EPOLLOUT))
				{
					cli.writeCgi(_client_map);  //An EPOLLOUT event on a pipe write-end is triggered simply by the availability of free space in the kernel pipe buffer, provided the read-end remains open.
				}
				// 4. CGI STDOUT PIPE: Ready to read output from CGI script
				else if (epoll_notified_fd == cli.getCgiProcess().cgi_stdout && (ev_mask & (EPOLLIN | EPOLLHUP)))
				{
					cli.readCgi(_client_map);
				}
			}
			catch(const std::exception& e)
			{
				std::cerr << e.what() << '\n';
				remove_client(epoll_notified_fd);
			}
		}
		//make function that sweeps every now and then even if there wasnt a timeout, but like in time like 10x or 100x the timeout amount, so it doesnt impact performance too much
		if (timestamp().tv_sec - _last_sweep.tv_sec > TIMEOUT_SEC)
		{
			std::cout << "checking connections" << std::endl;
			check_and_rm_stale();
		}
	}
	return true;
}




				// it = this->_client_map.find(epoll_notified_fd);
				// if (epoll_notified_fd == cli->_client_fd && (ev_mask & EPOLLIN))

				// if (it != _client_map.end())
				// {
				// 	std::cout << "[DEBUG] EPOLLIN on client fd: " << epoll_notified_fd << std::endl;
				// 	this->handleClient(it->second);
				// }
				// //add more error handling and throw more often in case of errors
