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
// 		server.epollLoop();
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

#include "Server.hpp"
#include "Client.hpp"
// #include "Client.hpp"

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
// void Server::new_client(int fd)
// {
// 	Client new_cli;

// 	new_cli._client_fd = fd;
// 	new_cli.keep_alive = true;
// 	new_cli._last_activity = timestamp();
// 	if (fd != -1)
// 	{
// 		// _client_map[fd] = client;
// 		_client_map.insert(std::make_pair(fd, new_cli));
// 	}
// }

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

Server::Server() : _server_fd(-1), _epoll_fd(-1), _server_address(), _last_sweep(timestamp())
{
	
}

Server::Server(const sockaddr_in& config) : _server_fd(-1), _epoll_fd(-1), _server_address(config), _last_sweep(timestamp())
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
	// Client new_Cli;
	int client_fd;
	
	while (true)
	{
		client_fd = accept(this->_server_fd, NULL, NULL);
		if (client_fd == -1)
			break ;
		if (fcntl(client_fd, F_SETFL, O_NONBLOCK) == -1)
		{
			close (client_fd);
			client_fd = -1;
			return (-1);
		}
		epoll_event event;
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
/*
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
		cli.respond.send_response(request);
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
*/
/*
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
			// int fd = events[i].data.fd;
			if (epoll_notified_fd == _server_fd)
			{
				//make proper try catch and throw and make accept client throw in case of error
				this->acceptClient();
			}
			else
			{
				std::map<int, Client>::iterator it;
				try
				{
					it = this->_client_map.find(epoll_notified_fd);
					if (it != _client_map.end())
					{
						this->handleClient(it->second);
					}
					//add more error handling and throw more often in case of errors
				}
				catch(const std::exception& e)
				{
					std::cerr << e.what() << '\n';
					remove_client(epoll_notified_fd);
				}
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
*/