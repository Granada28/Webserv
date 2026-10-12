#include "../include/Server.hpp"

void Server::handleClientWrite(Client& cli){

    std::cout << "[DEBUG] EPOLL OUT Triggered for client fd: " << cli._client_fd << std::endl;

    send(cli._client_fd, cli.response.raw_response.c_str() + cli.response.bytes_sent, cli.response.raw_response.size() - cli.response.bytes_sent, 0);
    cli.register_epollin();
	cli._last_activity.tv_sec = timestamp().tv_sec;
}