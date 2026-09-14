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