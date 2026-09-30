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
#include "ConfigParser.hpp"

volatile __sig_atomic_t man_interrupt = false;

void signal_handler(int something)
{
	man_interrupt = true;
	(void)something;
}

int main(int argc, char* argv[])
{
	// ── 1. Argument check ────────────────────────────────────────────────
	if (argc != 2)
	{
		std::cerr << "Usage: ./webserv <config_file>" << std::endl;
		std::cerr << "Example: ./webserv config/default.conf" << std::endl;
		return (1);
	}

	// ── 2. Parse configuration ───────────────────────────────────────────
	ConfigParser config;
	try
	{
		config.parse(argv[1]);
	}
	catch (const ConfigParser::ConfigException& e)
	{
		std::cerr << "Fatal: " << e.what() << std::endl;
		return (1);
	}

	const std::vector<ServerBlock>& servers = config.getServers();
	std::cout << "Config loaded: " << servers.size() << " server block(s)." << std::endl;

	// ── 3. Set up signal handler ─────────────────────────────────────────
	signal(SIGINT, signal_handler);

	// ── 4. Build server socket from first server block ───────────────────
	// TODO (Dev 2 — Networker): iterate all server blocks and create one
	//      Server instance per unique host:port combination.
	//      For now we use the first block only.
	const ServerBlock& first = servers[0];

	sockaddr_in server_address;
	server_address.sin_family      = AF_INET;
	server_address.sin_port        = htons(static_cast<uint16_t>(first.port));
	server_address.sin_addr.s_addr = inet_addr(first.host.c_str());

	Server server(server_address, config);

	try
	{
		if (server.epollSetup() == false)
			return (1);
		if (server.createServer() == false)
			return (1);
		std::cout << "Server listening on "
		          << first.host << ":" << first.port << std::endl;
	}
	catch (const std::exception& e)
	{
		std::cerr << e.what() << '\n';
		return (1);
	}

	// ── 5. Event loop ─────────────────────────────────────────────────────
	bool server_status = true;
	while (server_status == true && man_interrupt == false)
	{
		server_status = server.epollLoop();
	}
<<<<<<< HEAD

=======
	server.remove_all_clients();
>>>>>>> Judith
	if (server_status == false)
		return (1);
	std::cout << "Server successfully shutting down." << std::endl;
	return (0);
}