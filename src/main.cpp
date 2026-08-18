/* ************************************************************************** */
/*                                                                            */
/*                                                        :::      ::::::::   */
/*   main.cpp                                           :+:      :+:    :+:   */
/*                                                    +:+ +:+         +:+     */
/*   By: tanschpe <tanschpe@student.42wolfsburg.    +#+  +:+       +#+        */
/*                                                +#+#+#+#+#+   +#+           */
/*   Created: 2026/07/22 12:06:13 by tanschpe          #+#    #+#             */
/*   Updated: 2026/08/18 13:57:15 by tanschpe         ###   ########.fr       */
/*                                                                            */
/* ************************************************************************** */

#include "tempMono.hpp"
#include "Server.hpp"
volatile __sig_atomic_t man_interrupt = false;

void signal_handler(int something)
{
	man_interrupt = true;
	(void)something;
}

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
bool server_test(Server& server)
{
	//this is basically just the truct for server "configuration"
	// sockaddr_in	server_address;
	// server_address.sin_family = AF_INET;
	// server_address.sin_port = htons(TEST_PORT);
	// server_address.sin_addr.s_addr = inet_addr(TEST_ADDR);
	
	// Server server(server_address);

	if (man_interrupt == false)
	{
		if (server.createServer() != true)
		{
			return (false);
		}
		server.epollTest();
		// if (server.connectClient() != true)
		// {
		// 	return (false);
		// }
	}
	return (true);
}

int main (void)
{
	bool server_status = true;
	signal(SIGINT, signal_handler);

	sockaddr_in	server_address;
	server_address.sin_family = AF_INET;
	server_address.sin_port = htons(TEST_PORT);
	server_address.sin_addr.s_addr = inet_addr(TEST_ADDR);
	
	Server server(server_address);
	if (server.epollSetup() == false)
	{
		return (1);
	}
	if (server.createServer() == false)
	{
		return (1);
	}
	while (server_status == true && man_interrupt == false)
	{
		server_status = server.epollTest();
	}
	if (server_status == false)
		return (1);
	return (0);
}