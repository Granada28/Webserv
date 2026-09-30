/* ************************************************************************** */
/*                                                                            */
/*                                                        :::      ::::::::   */
/*   main.cpp                                           :+:      :+:    :+:   */
/*                                                    +:+ +:+         +:+     */
/*   By: tanschpe <tanschpe@student.42wolfsburg.    +#+  +:+       +#+        */
/*                                                +#+#+#+#+#+   +#+           */
/*   Created: 2026/07/22 12:06:13 by tanschpe          #+#    #+#             */
/*   Updated: 2026/09/17 10:45:58 by tanschpe         ###   ########.fr       */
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

int main (void)
{
	const Config config = Config::setup_test();
	
	bool server_status = true;
	signal(SIGINT, signal_handler);

	sockaddr_in	server_address;
	server_address.sin_family = AF_INET;
	server_address.sin_port = htons(TEST_PORT);
	server_address.sin_addr.s_addr = inet_addr(TEST_ADDR);
	
	Server server(server_address);
	server.config = config;
	try
	{
		if (server.epollSetup() == false)
		{
			return (1);
		}
		if (server.createServer() == false)
		{
			return (1);
		}
		std::cout << "Server successfully setup, starting now" << std::endl;
	}
	catch(const std::exception& e)
	{
		std::cerr << e.what() << '\n';
		return (1);
	}
	while (server_status == true && man_interrupt == false)
	{
		server_status = server.epollLoop();
	}
	server.remove_all_clients();
	if (server_status == false)
		return (1);
	std::cout << "Server successfully shutting down" << std::endl;
	return (0);
}