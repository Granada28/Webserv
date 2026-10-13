#include "../include/Server.hpp"

void Server::handleClientWrite(Client& cli){

    std::cout << "[DEBUG] EPOLL OUT Triggered for client fd: " << cli._client_fd << std::endl;

    send(cli._client_fd, cli.response.raw_response.c_str() + cli.response.bytes_sent, cli.response.raw_response.size() - cli.response.bytes_sent, 0);
    
    //reset parser for next request
    cli.parser.reset();
    cli.resetCgi(cli.cgi);
    //cli.parser.process(); // Process any remaining data in the input buffer for the next request
    
    cli.register_epoll(EPOLLIN);
	cli._last_activity.tv_sec = timestamp().tv_sec;
}