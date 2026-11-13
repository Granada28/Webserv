

#include "Server.hpp"
#include "Cgi.hpp"
#include "Client.hpp"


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
 * @brief in Progress, plan is for it to be an easy deletion function for a client
 */
void Server::remove_client(int fd)
{
	std::map<int, Client*>::iterator it = _client_map.find(fd);
	if (it == _client_map.end())
		return;
	if (fd != -1)
	{
		std::cout << "Removing client fd:" << fd << std::endl;
		epoll_ctl(_epoll_fd, EPOLL_CTL_DEL, fd, NULL);
		delete it->second;      // 1. Free the allocated heap memory
    	_client_map.erase(it);  // 2. Remove the entry from the map
	}
}

void Server::remove_all_clients()
{
	while(!_client_map.empty())
	{
		std::map<int, Client*>::iterator it = _client_map.begin();
		int fd = it->first;
		remove_client(fd);
	}
}

void Server::check_and_rm_stale()
{
	std::map<int, Client*>::iterator it = _client_map.begin();
	while(it != _client_map.end())
	{
		int fd = it->first;
		timespec last = (*it->second)._last_activity;
		++it;
		if (timestamp().tv_sec - last.tv_sec > CLIENT_TIMEOUT_SEC)
			remove_client(fd);
	}
	//_last_sweep = timestamp();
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
	if (_client_map.empty() != true)
	{
		this->remove_all_clients();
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

	// std::map<int,Client>
	//_client_map.insert(std::make_pair(fd, Client(fd, this->_epoll_fd, port, this->config))); // A temporary Client is constructed on the stack, copied into the map and deleted afterwards
		
	// std::map<int,Client*> Better use Pointer:
	_client_map[fd] = new Client(fd, this->_epoll_fd, port, this->config);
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

/**
 * @brief This functio is supposed to send the response safely even when send cant send the full response
 */

bool Server::respond(Client& cli)
{
	ssize_t sent = 0;

	std::cout << "\033[32m[[[[ACTUALLY GOING HERE]]]]\033[0m" << cli.response.is_ready << std::endl;//here because we never go into the actuall epoll way to send
	cli._last_activity = timestamp();
	// if (cli.response.is_ready == true)
	{
		if (cli._bytes_sent == 0 && cli._bytes_to_send == 0)
		{
			cli._bytes_to_send = cli.response.raw_response.length();
		}
		sent = send(cli._client_fd, cli.response.raw_response.c_str() + cli._bytes_sent , cli._bytes_to_send - cli._bytes_sent, MSG_NOSIGNAL);
		if (sent < 0)
		{
			// remove_client(cli._client_fd);//check whether to remove client or not, might be that one shouldnt remove it here even with the erro return
			return (false);
		}
		else
		{
			cli._bytes_sent += sent;
		}
		if (cli._bytes_sent == cli._bytes_to_send)
		{
			cli._bytes_sent = 0;
			cli._bytes_to_send = 0;
			//reset response WATCH OUT FOR OTHER CALLS OF IT
			cli.response.reset();
			if (cli.keep_alive != true)
			{
				remove_client(cli._client_fd);
				return (true);
			}
			else
			{
				cli._last_activity = timestamp();
				cli.register_epollin();
				return (true);
			}
		}
		return (true);
	}
	// else if (!cli.response.is_ready)
	// {
	// 	std::cout << "Response is not ready" << std::endl;
	// 	return (true);
	// }
	return (false);
}

void	Server::handlePost(Client& cli, const LocationBlock* loc)
{
	(void)loc;  // method/upload permission is checked before dispatch (is_method_allowed / inspect_target)
	std::cout << "\033[31m[[[[ACTUALLY GOING HERE]]]]\033[0m" << cli.response.is_ready << std::endl;
	struct stat sta;
	const std::string& path = cli.targetPath() + "/" + "testfile";

	
	if (path.empty() || path[path.size() - 1] == '/')
	{
		return (cli.sendErrorResponse(400));
	}
	if (stat(path.c_str(), &sta) == 0)
	{
		std::cout << "\033[31m][ERROR 409]]\033[0m" << path << loc->upload_store <<  std::endl;
		return (cli.sendErrorResponse(409));
	}
	if (errno != ENOENT)
	{
		return (cli.sendErrorResponse(500));
	}
	std::ofstream out(path.c_str(), std::ios::binary);
	if (!out.is_open())
	{
		if (errno == EACCES)
			return (cli.sendErrorResponse(403));
		if (errno == ENOENT)
			return (cli.sendErrorResponse(404));
		return (cli.sendErrorResponse(500));
	}
	if (!cli.parser.request.body.empty())
		out.write(cli.parser.request.body.data(), cli.parser.request.body.size());
	out.close();
	if (out.fail())
		return (cli.sendErrorResponse(500));
	cli.response.reset();
	cli.response.statusCode = "201";
	cli.response.statusMessage = "Created";
	cli.response.headers["Location"] = cli.parser.request.path;
	cli.response.headers["Content-Length"] = "0";
	cli.response.serialize();
	cli.register_epollout();
}

void	Server::handleDelete(Client& cli)
{
	//check which file it wants to delete
	//check if file is allowed by config
	//check whether file exists
	//remove file
	std::cout << "\033[34m[[[[ACTUALLY GOING HERE]]]]\033[0m" << cli.response.is_ready << std::endl;
	struct stat sta;
	
	if (stat(cli.targetPath().c_str(), &sta) == -1)
	{
		if (errno == ENOENT)
			return (cli.sendErrorResponse(404));
		else
			return (cli.sendErrorResponse(500));
	}
	if (!S_ISREG(sta.st_mode))
	{
		return (cli.sendErrorResponse(403));
	}
	if (unlink(cli.targetPath().c_str()) == -1)
	{
		if (errno == EACCES)
			return (cli.sendErrorResponse(403));
		else
			return (cli.sendErrorResponse(500));
	}
	cli.response.reset();
	cli.response.statusCode = "204";
	cli.response.statusMessage = "No Content";
	cli.response.headers["Content-Length"] = "0";
	cli.response.serialize();
	cli.register_epollout();
}

/*
bool Server::respond(Client& cli, int fd)
{
	ssize_t sent = 0;

	//std::cout << "\033[32m[[[[ACTUALLY GOING HERE]]]]\033[0m" << cli.response.is_ready << std::endl;//here because we never go into the actuall epoll way to send
	//cli._last_activity = timestamp();
	// if (cli.response.is_ready == true)
	{
		//Just for testing
		std::cout << cli._bytes_sent << std::endl;
		std::cout << cli._bytes_to_send  << std::endl;
		cli._bytes_sent = 0;
		cli._bytes_to_send = cli.response.raw_response.size();
		//exit(0);
		
		if (cli._bytes_sent == 0 && cli._bytes_to_send == 0)
		{
			cli._bytes_to_send = cli.response.raw_response.length();
		}
		sent = send(cli._client_fd, cli.response.raw_response.c_str() + cli._bytes_sent , cli._bytes_to_send - cli._bytes_sent, MSG_NOSIGNAL);
		if (sent < 0)
		{
			// remove_client(cli._client_fd);//check whether to remove client or not, might be that one shouldnt remove it here even with the erro return
			return (false);
		}
		else
		{
			cli._bytes_sent += sent;
		}
		if (cli._bytes_sent == cli._bytes_to_send)
		{
			if (cli.keep_alive != true)
			{
				remove_client(cli._client_fd);
				return (true);
			}
			else{
				cli.resetAfterResponding();
				cli.registerEpoll(EPOLLIN);
				cli._last_activity = timestamp();
				
				//maybe set flag for when InputBuffer of that client is not empty: if(!cli->parser.InputBuffer().empty()) which means more requests in queue. Would need to implement PostedEvents Logic from Ngnix (only few lines of code)
				return (true);
			}
		}
		return (true);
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
}*/

void	Server::handlePost(Client& cli, const LocationBlock* loc)
{
	(void)loc;  // method/upload permission is checked before dispatch (is_method_allowed / inspect_target)
	struct stat sta;
	const std::string& path = cli.targetPath();

Client* Server::findOwner(int fd)
{
    // Find the owner of a given file descriptor
    std::map<int,int>::iterator cgiFd = _cgi_map.find(fd);
    int owner = -1;
	if(cgiFd != _cgi_map.end()){
		owner = cgiFd->second; //pipe fd belongs to this client
	}
	else{
		owner = fd;   // fd is this client socket fd
	}

    std::map<int,Client*>::iterator c = _client_map.find(owner);
	if(c == _client_map.end()){
		return NULL; //owner not found, maybe disconnected
	}
	else{
		return c->second; //return pointer to client
	}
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
			
			// LISTENING SOCKET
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
			
			// std::map<int, Client>::iterator it = this->_client_map.find(epoll_notified_fd);
			// if (it == this->_client_map.end())
        	// {
            // 	// Socket event fired for an untracked FD (already closed/removed)
            // 	continue;
        	// }

			// Client& cli = it->second;
			Client* owner = findOwner(epoll_notified_fd);
			if (!owner)
				continue;                       // untracked/stale fd
			Client& cli = *owner;
			try
			{
				// CGI STDIN PIPE: write request body to script
				if (epoll_notified_fd == cli.cgi.cgi_stdin)
				{
					if (ev_mask & (EPOLLOUT | EPOLLERR))
						writeCgi(cli);
				}
				// CGI STDOUT PIPE: read script output (HUP just means the script closed its end)
				else if (epoll_notified_fd == cli.cgi.cgi_stdout)
				{
					if (ev_mask & (EPOLLIN | EPOLLHUP | EPOLLERR))
						readCgi(cli);
				}
				// CLIENT SOCKET
				else if (epoll_notified_fd == cli._client_fd)
				{
					bool client_alive = true;
					if (ev_mask & (EPOLLERR | EPOLLHUP | EPOLLRDHUP))
					{
						remove_client(cli._client_fd);
						continue;
					}
					if (ev_mask & EPOLLIN)
						handleClientRead(cli);
					if (_client_map.count(epoll_notified_fd) && (ev_mask & EPOLLOUT))
					{
						// handleClientWrite(cli);   // re-check: the read may have removed the client
						this->respond(cli);
					}
				}
				// else: stale _cgi_map entry pointing at a client whose pipes were already reset -> ignore
			}
			catch (const std::exception& e)
			{
				std::cerr << e.what() << '\n';
				remove_client(cli._client_fd);    // NOT epoll_notified_fd, it may be a pipe fd
			}
		}
		time_t now = timestamp().tv_sec;
		//make function that sweeps every now and then even if there wasnt a timeout, but like in time like 10x or 100x the timeout amount, so it doesnt impact performance too much
		if (now - _last_sweep.tv_sec > SWEEP_INTERVAL_SEC)
		{
			timeoutMonitor(now);
		}
	}
	return true;
}

void Server::timeoutMonitor(time_t now){


	std::cout << "checking connections" << std::endl;
	
	_last_sweep.tv_sec = now;
	
	std::map<int, Client*>::iterator it = _client_map.begin();
	//Iterate Client map
    while (it != _client_map.end())
    {
		std::map<int, Client*>::iterator current = it++; //returns copy of current iterator, then advances iterator (post increment)
	
		int fd = current->first;
		Client& cli = *current->second;
		
		//Check cgi if client has active cgi
		if (cli.cgi.state == CGI_RUNNING) {
			cgiCheckTimeout(cli);
			continue; // Skip the regular idle socket check while CGI executes
		}
		else if(now - cli._last_activity.tv_sec > CLIENT_TIMEOUT_SEC)
        {
            std::cout << "[TIMEOUT] Client fd:" << fd << " timed out after "
                      << (now - cli._last_activity.tv_sec) << "s of inactivity" << std::endl;

            // Optional: send standard "408 Request Timeout" response before closing if desired
            remove_client(fd);
        }
	}
	check_and_rm_stale();

	
}


// it = this->_client_map.find(epoll_notified_fd);
// if (epoll_notified_fd == cli->_client_fd && (ev_mask & EPOLLIN))

// if (it != _client_map.end())
// {
// 	std::cout << "[DEBUG] EPOLLIN on client fd: " << epoll_notified_fd << std::endl;
// 	this->handleClient(it->second);
// }
// //add more error handling and throw more often in case of errors
