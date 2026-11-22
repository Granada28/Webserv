#include "../include/Server.hpp"

void Server::handleClientWrite(Client& cli){

    std::cout << "[DEBUG] EPOLL OUT Triggered for client fd: " << cli._client_fd << std::endl;

    ssize_t sent = send(cli._client_fd, cli.response.raw_response.c_str() + cli.response.bytes_sent, cli.response.raw_response.size() - cli.response.bytes_sent, MSG_NOSIGNAL);
    if (sent <= 0)
    {
        remove_client(cli._client_fd);
        return;
    }
    
    
    //reset parser for next request/incomung data
    cli.parser.reset();
    cli.cgi.reset();
    
    //Continue processing any remaining data in the input buffer for the next request
    if(!cli.parser.InputBuffer().empty()){
        std::cout << "[DEBUG] Remaining data in input buffer after response sent. Processing next request." << std::endl;
        process_input_buffer(cli);
    }
    std::cout << "[DEBUG] Finished Parsing and Responding to Request buffer for Client fd: " << cli._client_fd << std::endl;
    
    //return to epoll event loop and receive more data from client
    cli.registerEpoll(EPOLLIN);
    cli._last_activity.tv_sec = timestamp().tv_sec;
}