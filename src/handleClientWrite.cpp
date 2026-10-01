#include "../include/Server.hpp"

void Server::handleClientWrite(Client& cli){

    std::cout << "[DEBUG] EPOLL OUT Triggered for client fd: " << cli._client_fd << std::endl;

    // 4. Clean up connection for testing
    // Remove from epoll and close socket so the browser stops its loading spinner
    epoll_ctl(this->_epoll_fd, EPOLL_CTL_DEL, cli._client_fd, NULL);
    close(cli._client_fd);
    this->_client_map.erase(cli._client_fd);

}