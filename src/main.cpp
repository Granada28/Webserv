/* ************************************************************************** */
/*                                                                            */
/*                                                        :::      ::::::::   */
/*   main.cpp                                           :+:      :+:    :+:   */
/*                                                    +:+ +:+         +:+     */
/*   By: tanschpe <tanschpe@student.42wolfsburg.    +#+  +:+       +#+        */
/*                                                +#+#+#+#+#+   +#+           */
/*   Created: 2026/07/22 12:06:13 by tanschpe          #+#    #+#             */
/*   Updated: 2026/07/23 14:13:58 by tanschpe         ###   ########.fr       */
/*                                                                            */
/* ************************************************************************** */

#include "tempMono.hpp"
#define TEST_ADDR "127.0.0.1"
#define TEST_PORT 9001
#define TEST_FILE "config/test_htmls/index_test.html"
#define TEST_RESPONSE "HTTP/1.1 200 OK\r\n\r\n"

//socket
//bind
//listen
//epoll create
//epoll wait
bool server_test()
{
	//this is basically just the truct for server "configuration"
	sockaddr_in	server_address;
	server_address.sin_family = AF_INET;
	server_address.sin_port = htons(TEST_PORT);
	server_address.sin_addr.s_addr = inet_addr(TEST_ADDR);

	//here I create the actual server socket
	int server_fd = socket(AF_INET, SOCK_STREAM, 0);
	if (server_fd == -1)
	{
		std::cerr << "Socket went wrong" << std::endl;
		return (false);
	}
	//reusability of the socket, so you can just restart it fast without waiting and then binding to server
	int opt = 1;
	setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));
	if (bind(server_fd, (struct sockaddr*)&server_address, sizeof(server_address)) == -1)
	{
		std::cerr << "Bind went wrong" << std::endl;
		return (false);
	}
	//listening in the server socket
	if (listen (server_fd, 5) != 0)
	{
		std::cerr << "Listen went wrong" << std::endl;
		return (false);
	}
	//this creates the actual socket to the specific client
	//I still need to make all of this loop
	int client_fd = accept (server_fd, NULL, NULL);
	char buf[2048] = {0};
	recv(client_fd, buf, sizeof(buf), 0);
	std::cout << "Idk what this is going to be\n" << buf << std::endl;
	send(client_fd, TEST_RESPONSE, strlen(TEST_RESPONSE), 0);
	
	std::ifstream test_stream;
	test_stream.open(TEST_FILE, std::ifstream::in);
	for (std::string buf; std::getline(test_stream, buf, '\n');)
	{
		send(client_fd, buf.c_str(), strlen(buf.c_str()), 0);
	}
	close (server_fd);
	return (true);
}

int main (void)
{
	if (server_test() == false)
		return 1;
	return (0);
}