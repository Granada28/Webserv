/* ************************************************************************** */
/*                                                                            */
/*                                                        :::      ::::::::   */
/*   Server.hpp                                         :+:      :+:    :+:   */
/*                                                    +:+ +:+         +:+     */
/*   By: tanschpe <tanschpe@student.42wolfsburg.    +#+  +:+       +#+        */
/*                                                +#+#+#+#+#+   +#+           */
/*   Created: 2026/08/17 13:01:16 by tanschpe          #+#    #+#             */
/*   Updated: 2026/08/17 13:59:15 by tanschpe         ###   ########.fr       */
/*                                                                            */
/* ************************************************************************** */

#ifndef SERVER_HPP
# define SERVER_HPP

#include "tempMono.hpp"

class Server
{
	public:
		Server();
		Server(const sockaddr_in& config);
		~Server();
		//make copy (=) and copy assignment constructor(Server(Server))
		bool	createServer();
		bool	connectClient();
	private:
		int _server_fd;
		sockaddr_in	_server_address;
};

#endif