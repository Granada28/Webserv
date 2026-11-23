

#include "Server.hpp"
#include "Cgi.hpp"
#include "Client.hpp"


/**
 * @brief Util function that returns a "timespec" struct populated via std::time()
*/
timespec timestamp()
{
	timespec	ts;

	ts.tv_sec = std::time(NULL);
	ts.tv_nsec = 0;
	if (ts.tv_sec == static_cast<time_t>(-1))
		throw std::runtime_error("time error in timestamp()");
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
		Client* cli = it->second;
		cli->cgiUnregisterFd(cli->cgi.cgi_stdin, _cgi_map);
		cli->cgiUnregisterFd(cli->cgi.cgi_stdout, _cgi_map);
		if (cli->cgi.pid > 0)
		{
			int status;
			if (waitpid(cli->cgi.pid, &status, WNOHANG) == 0)
			{
				kill(cli->cgi.pid, SIGKILL);
				waitpid(cli->cgi.pid, &status, 0);
			}
			cli->cgi.pid = -1;
		}
		epoll_ctl(_epoll_fd, EPOLL_CTL_DEL, fd, NULL);
		close(fd);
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
	if (!_client_map.empty())
	{
		this->remove_all_clients();
	}
	for (size_t i = 0; i < _zombies.size(); ++i)
	{
		int status;
		waitpid(_zombies[i], &status, WNOHANG);
	}
	for (std::map<int, int>::iterator it = _listen_ports.begin(); it != _listen_ports.end(); ++it)
	{
		if (it->first != -1 && it->first != _server_fd)
			close(it->first);
	}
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
	_listen_ports[_server_fd] = ntohs(_server_address.sin_port);
	return (true);
}

bool Server::addListener(const std::string& host, int port)
{
	// Skip if this port is already bound by an earlier server block
	for (std::map<int, int>::const_iterator it = _listen_ports.begin(); it != _listen_ports.end(); ++it)
	{
		if (it->second == port)
			return (true);
	}

	int fd = socket(AF_INET, SOCK_STREAM, 0);
	if (fd == -1)
		return (false);

	int opt = 1;
	setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

	sockaddr_in addr;
	std::memset(&addr, 0, sizeof(addr));
	addr.sin_family      = AF_INET;
	addr.sin_port        = htons(static_cast<uint16_t>(port));
	addr.sin_addr.s_addr = inet_addr(host.c_str());

	if (bind(fd, (struct sockaddr*)&addr, sizeof(addr)) == -1)
	{
		std::cerr << "Bind went wrong for " << host << ":" << port << std::endl;
		close(fd);
		return (false);
	}
	if (listen(fd, MAX_CLIENT_AMOUNT) != 0)
	{
		std::cerr << "Listen went wrong for " << host << ":" << port << std::endl;
		close(fd);
		return (false);
	}
	fcntl(fd, F_SETFL, O_NONBLOCK);

	epoll_event ev;
	std::memset(&ev, 0, sizeof(ev));
	ev.events  = EPOLLIN;
	ev.data.fd = fd;
	if (epoll_ctl(_epoll_fd, EPOLL_CTL_ADD, fd, &ev) == -1)
	{
		close(fd);
		return (false);
	}
	_listen_ports[fd] = port;
	std::cout << "Server listening on " << host << ":" << port << std::endl;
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
void Server::new_client(int fd, int port)
{
	if (fd == -1)
        return;

	_client_map[fd] = new Client(fd, this->_epoll_fd, port, this->config);
}

int Server::acceptClient(int listen_fd, int port)
{
	int client_fd;
	while (true)
	{
		client_fd = accept(listen_fd, NULL, NULL);
		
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
		new_client(client_fd, port);
	}
	return client_fd;
}

/**
 * @brief This functio is supposed to send the response safely even when send cant send the full response
 */

void Client::resetAfterResponding(){

	// Reset everything but the input buffer 
	_bytes_sent = 0;
	_bytes_to_send = 0;
	response.reset();
	parser.reset();
	cgi.reset();

}

bool Server::respond(Client& cli)
{
	ssize_t sent = 0;

	// if (cli.response.is_ready == true)
	{
		if (cli._bytes_to_send == 0)
		{
			// HEAD: same headers as GET, but never a body
			if (cli.parser.request.method == "HEAD")
			{
				size_t hdr_end = cli.response.raw_response.find("\r\n\r\n");
				if (hdr_end != std::string::npos)
					cli.response.raw_response.erase(hdr_end + 4);
			}
			cli._bytes_sent = 0;
			cli._bytes_to_send = cli.response.raw_response.length();
		}
		sent = send(cli._client_fd, cli.response.raw_response.c_str() + cli._bytes_sent , cli._bytes_to_send - cli._bytes_sent, MSG_NOSIGNAL);
		if (sent <= 0)
		{
			remove_client(cli._client_fd);
			return (false);
		}
		else
		{
			cli._bytes_sent += sent;
			cli._last_activity = timestamp();
		}
		if (cli._bytes_sent == cli._bytes_to_send)
		{
			std::cout << "[DEBUG] Finished sending response with status code:" << cli.response.statusCode << std::endl;
			if (cli.keep_alive != true)
			{
				// if (cli.discard_request_body)
				// {
				// 	shutdown(cli._client_fd, SHUT_WR);
				cli.resetAfterResponding();
				// 	cli.registerEpoll(EPOLLIN);
				// 	return (true);
				// }
				remove_client(cli._client_fd);
				return (true);
			}
			else
			{
				cli.resetAfterResponding();
				cli.registerEpoll(EPOLLIN);
				cli._last_activity = timestamp();
				// if (!cli.parser.InputBuffer().empty())
				// 	process_input_buffer(cli);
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

static std::string sizeToString(size_t n)
{
	std::ostringstream ss;
	ss << n;
	return ss.str();
}

void	Server::handlePost(Client& cli, const LocationBlock* loc)
{
	const std::string& body = cli.parser.request.body;

	cli.response.reset();
	if (loc != NULL && !loc->upload_store.empty())
	{
		std::string uri = cli.parser.request.path;
		std::string name;
		size_t slash = uri.find_last_of('/');
		if (slash != std::string::npos)
			name = uri.substr(slash + 1);
		if (name.empty() || uri == loc->path || uri == loc->path + "/")
		{
			static unsigned long counter = 0;
			name = "upload_" + sizeToString(static_cast<size_t>(time(NULL))) + "_" + sizeToString(counter++);
		}
		std::string dir = loc->upload_store;
		if (dir.empty() || dir[dir.size() - 1] != '/')
			dir += '/';
		std::string path = dir + name;

		struct stat sta;
		if (stat(path.c_str(), &sta) == 0 && !S_ISREG(sta.st_mode))
			return (cli.sendErrorResponse(409));
		std::ofstream out(path.c_str(), std::ios::binary | std::ios::trunc);
		if (!out.is_open())
		{
			if (errno == EACCES)
				return (cli.sendErrorResponse(403));
			if (errno == ENOENT)
				return (cli.sendErrorResponse(404));
			return (cli.sendErrorResponse(500));
		}
		if (!body.empty())
			out.write(body.data(), static_cast<std::streamsize>(body.size()));
		out.close();
		if (out.fail())
			return (cli.sendErrorResponse(500));
		std::string loc_uri = loc->path;
		if (loc_uri.empty() || loc_uri[loc_uri.size() - 1] != '/')
			loc_uri += '/';
		cli.response.statusCode = "201";
		cli.response.statusMessage = "Created";
		cli.response.headers["Location"] = loc_uri + name;
		cli.response.body = "File uploaded: " + loc_uri + name + "\n";
	}
	else
	{
		cli.response.statusCode = "200";
		cli.response.statusMessage = "OK";
		cli.response.body = "POST received: " + sizeToString(body.size()) + " bytes\n";
	}
	std::cout << "[DEBUG] End of Upload funtcion. Client fd: "<< cli._client_fd << std::endl;
	cli.response.headers["Content-Type"] = "text/plain";
	cli.response.headers["Content-Length"] = sizeToString(cli.response.body.size());
	cli.response.headers["Connection"] = cli.keep_alive ? "keep-alive" : "close";
	cli.response.serialize();
	cli.registerEpoll(EPOLLOUT);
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
	cli.registerEpoll(EPOLLOUT);
}

void	Server::handlePlainPost(Client& cli)
{
	cli.response.reset();
	cli.response.statusCode = "200";
	cli.response.statusMessage = "OK";
	cli.response.headers["Content-Length"] = "0";
	cli.response.serialize();
	cli.registerEpoll(EPOLLOUT);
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
		if (sent <= 0)
		{
			remove_client(cli._client_fd);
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
		int n = epoll_wait(_epoll_fd, events, MAX_CLIENT_AMOUNT, 1000); // wake up at least once per second for timeouts
		//make timeout sweep
		for (int i = 0; i < n; i++)
		{
			int epoll_notified_fd = events[i].data.fd;
			uint32_t ev_mask = events[i].events;
			
			// LISTENING SOCKETS
			std::map<int, int>::const_iterator lit = _listen_ports.find(epoll_notified_fd);
			if (lit != _listen_ports.end())
			{
				try {
                	this->acceptClient(lit->first, lit->second);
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
			//std::cout << "[DEBUG] CHECKING CGI TIMEOUT" << std::endl;
			continue; // Skip the regular idle socket check while CGI executes
		}
		else if(cli.cgi.state == CGI_ZOMBIE){ //Force Kill after eof (All fds are already unregistered)
			std::cout << "[DEBUG] Cleaning up Zombie" << std::endl; 
			cli.cgiKillProcess(cli);
			cli.cgi.state = CGI_COMPLETE;
		}
		else if(now - cli._last_activity.tv_sec > CLIENT_TIMEOUT_SEC)
        {
            std::cout << "[TIMEOUT] Client fd:" << fd << " timed out after "
                      << (now - cli._last_activity.tv_sec) << "s of inactivity" << std::endl;

            // Optional: send standard "408 Request Timeout" response before closing if desired
            remove_client(fd);
        }
	}
}


// it = this->_client_map.find(epoll_notified_fd);
// if (epoll_notified_fd == cli->_client_fd && (ev_mask & EPOLLIN))

// if (it != _client_map.end())
// {
// 	std::cout << "[DEBUG] EPOLLIN on client fd: " << epoll_notified_fd << std::endl;
// 	this->handleClient(it->second);
// }
// //add more error handling and throw more often in case of errors
