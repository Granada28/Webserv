/* ************************************************************************** */
/*                                                                            */
/*                                                        :::      ::::::::   */
/*   Server.hpp                                         :+:      :+:    :+:   */
/*                                                    +:+ +:+         +:+     */
/*   By: jpaselt <jpaselt@student.42.fr>            +#+  +:+       +#+        */
/*                                                +#+#+#+#+#+   +#+           */
/*   Created: 2026/08/17 13:01:16 by tanschpe          #+#    #+#             */
/*   Updated: 2026/11/03 16:57:55 by jpaselt          ###   ########.fr       */
/*                                                                            */
/* ************************************************************************** */

#ifndef SERVER_HPP
#define SERVER_HPP

#include "tempMono.hpp"
#include "Client.hpp"
#include "Responder.hpp"
#include "ConfigParser.hpp"

enum FdType { FD_LISTEN, FD_CLIENT, FD_CGI_IN, FD_CGI_OUT };

struct FdInfo
{
    FdType type;
    int    client_fd;   // owning client (== fd itself for FD_CLIENT)
};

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
		bool	respond(Client& cli);
		
		//epoll loop
		int		acceptClient();
		Client* findOwner(int fd);
		bool	handleClientRead(Client& cli);
		void    readCgi(Client& cli);
		void	writeCgi(Client& cli);
		void	handleClientWrite(Client& client);

		void	new_client(int fd);//, Client& client
		void	remove_client(int fd);
		void	remove_all_clients();
		void	check_and_rm_stale();
		
		//cgi Process
		static void closeFd(int& fd);
		
		
		//getter
		const int& getEpollFd() const { return _epoll_fd; }		//need it to register CGI
		
		const ConfigParser&		config;								//should be const and private
	private:
		int						_server_fd;
		int						_epoll_fd;
		sockaddr_in				_server_address;

		std::map<int, Client*>	_client_map;
		std::map<int, int>		_cgi_map;
		std::vector<pid_t>		_zombies;     // finished CGI children that still need to be reaped
		std::map<int, FdInfo>   _fd_map;       // every fd epoll knows about

		epoll_event				_events[MAX_CLIENT_AMOUNT];
		timespec				_last_sweep;

		void timeoutMonitor(time_t now);

		//From inside handleClientRead
		void	process_input_buffer(Client& cli);
		void	handle_request(Client& cli);
		void	serve_target(Client& cli, ResourceType type, const LocationBlock* loc);
		void	serve_directory(Client& cli, const std::string& targetPath, const LocationBlock* loc);
		void 	serve_static_file(Client& cli, const std::string& targetPath);
		void	serve_Cgi(Client& cli);

		void	handlePost(Client& cli, const LocationBlock* loc);
		void	handleDelete(Client& cli);

		//Monitor CGi Process
		bool cgiAddToEpoll(const int& client_fd, const int& pipe_fd, uint32_t events);
		void cgiFail(Client& cli, int status);
		void cgiOutputToResponse(Client& cli);
		void cgi_check_child_exit(Client& cli); //could be bool and of CgiHandler or Client.hpp
		void cgiCheckTimeout(Client& cli);
		void cgiUnregisterFd(int& fd);
		void cgiComplete(Client& cli);
};
	
timespec 	timestamp();
bool		set_nonblocking(const int& fd);


#endif