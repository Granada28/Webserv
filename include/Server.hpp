/* ************************************************************************** */
/*                                                                            */
/*                                                        :::      ::::::::   */
/*   Server.hpp                                         :+:      :+:    :+:   */
/*                                                    +:+ +:+         +:+     */
/*   By: tanschpe <tanschpe@student.42wolfsburg.    +#+  +:+       +#+        */
/*                                                +#+#+#+#+#+   +#+           */
/*   Created: 2026/08/17 13:01:16 by tanschpe          #+#    #+#             */
/*   Updated: 2026/09/04 10:19:05 by tanschpe         ###   ########.fr       */
/*                                                                            */
/* ************************************************************************** */

#ifndef SERVER_HPP
# define SERVER_HPP

#include "tempMono.hpp"
// #include "Client.hpp"

class Server
{
	public:
		Server();
		Server(const sockaddr_in& config);
		~Server();
		//make copy (=) and copy assignment constructor(Server(Server))
		bool	createServer();
		bool	connectClient();
		bool	epollTest();
		bool	epollSetup();
		int		acceptClient();
		void	handleClient(int fd);
	private:
		int _server_fd;
		int _epoll_fd;
		sockaddr_in	_server_address;
		// Client clients[MAX_CLIENT_AMOUNT];
};

#endif