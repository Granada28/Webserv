/* ************************************************************************** */
/*                                                                            */
/*                                                        :::      ::::::::   */
/*   Server.hpp                                         :+:      :+:    :+:   */
/*                                                    +:+ +:+         +:+     */
/*   By: tanschpe <tanschpe@student.42wolfsburg.    +#+  +:+       +#+        */
/*                                                +#+#+#+#+#+   +#+           */
/*   Created: 2026/08/17 13:01:16 by tanschpe          #+#    #+#             */
/*   Updated: 2026/09/14 16:22:14 by tanschpe         ###   ########.fr       */
/*                                                                            */
/* ************************************************************************** */

#ifndef SERVER_HPP
# define SERVER_HPP

#include "tempMono.hpp"
#include "Client.hpp"
#include "ConfigParser.hpp"
class Server
{
	public:
		Server();
		Server(const sockaddr_in& addr, const ConfigParser& cfg);
		~Server();
		//make copy (=) and copy assignment constructor(Server(Server))
		bool	createServer();
		bool	connectClient();
		bool	epollLoop();
		bool	epollSetup();
		int		acceptClient();
		void	handleClient(Client& cli);
		bool	respond(Client& cli, int fd);

		void new_client(int fd);//, Client& client
		void remove_client(int fd);
		void remove_all_clients();
		void check_and_rm_stale();
	private:
		int						_server_fd;
		int						_epoll_fd;
		sockaddr_in				_server_address;
		std::map<int, Client>	_client_map;
		epoll_event				_events[MAX_CLIENT_AMOUNT];
		timespec				_last_sweep;
		const ConfigParser*			_config; // NULL when default-constructed
};

#endif