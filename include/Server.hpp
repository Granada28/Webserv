/* ************************************************************************** */
/*                                                                            */
/*                                                        :::      ::::::::   */
/*   Server.hpp                                         :+:      :+:    :+:   */
/*                                                    +:+ +:+         +:+     */
/*   By: tanschpe <tanschpe@student.42wolfsburg.    +#+  +:+       +#+        */
/*                                                +#+#+#+#+#+   +#+           */
/*   Created: 2026/08/17 13:01:16 by tanschpe          #+#    #+#             */
/*   Updated: 2026/09/29 16:40:53 by tanschpe         ###   ########.fr       */
/*                                                                            */
/* ************************************************************************** */

#ifndef SERVER_HPP
# define SERVER_HPP

#include "tempMono.hpp"
#include "Client.hpp"
#include "Responder.hpp"
#include "ConfigParser.hpp"

class Server
{
	public:
		Server();
		Server(const sockaddr_in& config, const ConfigParser& configParser);
		Server(const sockaddr_in& config);
		~Server();
		//make copy (=) and copy assignment constructor(Server(Server))
		bool	createServer();
		bool	epollLoop();
		bool	epollSetup();
		bool	respond(Client& cli, int fd);
		
		//epoll loop
		int		acceptClient();
		void	handleClientRead(Client& cli);
		void    readCgi(Client& cli);
		void	writeCgi(Client& cli);
		void	handleClientWrite(Client& client);

		void	new_client(int fd);//, Client& client
		void	remove_client(int fd);
		void	remove_all_clients();
		void	check_and_rm_stale();
		static void closeFd(int& fd);

		//getter
		const int& getEpollFd() const { return _epoll_fd; }		//need it to register CGI
		
		const ConfigParser&		config;								//should be const and private
	private:
		int						_server_fd;
		int						_epoll_fd;
		sockaddr_in				_server_address;

		std::map<int, Client&>	_client_map;
		std::map<int, int>		_cgi_to_client;  
		epoll_event				_events[MAX_CLIENT_AMOUNT];
		timespec				_last_sweep;

		//From inside handleClientRead
		void	handle_request(Client& cli);
		void	serve_target(Client& cli, ResourceType type, const LocationBlock* loc);
		void	serve_directory(Client& cli, const std::string& targetPath, const LocationBlock* loc);
		void 	serve_static_file(Client& cli, const std::string& targetPath);

				//cgi
		void 	failCgi(Client& cli, int status);
		void	finishCgi(cli);
		void	unregisterCgiFd(int& fd);
};

timespec timestamp();

bool add_to_epoll(const int& epoll_fd, const int& fd, uint32_t events);
bool set_nonblocking(const int& fd);


#endif