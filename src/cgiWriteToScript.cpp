
#include "Server.hpp"

void Client::closeCgiWritePipe() {
    //close cgi_stdin pipe, delete their epoll
    //closing pipe meand Child has complete input and can now run.
    //function needs to return safely
    if (_cgi.cgi_stdin != -1) {
        close(_cgi.cgi_stdin);
        _cgi.cgi_stdin = -1;
    }
    //unregister cgi_stdin from epoll (EPOLL_CTL_DEL) if it was registered. 
}

/*
 * Writes the HTTP request body to the CGI child process via the parent output pipe.
 * This function is called when the client sends a POST request with a body.
 * This function can be called from runCGI() on the first attenpt to write the body, 
 * OR from the epoll event loop when the pipe is ready for writing (EPOLLOUT).
 * write function closes fd if body is empty or fully written.
*/
void Client::writeCgi( std::map<int, Client>& _client_map) {
    // Parent must write HTTP req.body (std::string) to Script Child in case of HTTP POST Request)
    // HTTP Request Headers have been passed to Child via envMap
    if (this->_cgi.cgi_stdin == -1) {
        return;
    }
    while (_cgi.bytes_left > 0) {
        ssize_t written = write(
                _cgi.cgi_stdin,
                _cgi.body_to_write + _cgi.total_bytes_written,
                _cgi.bytes_left
            );
        if (written > 0){
            _cgi.bytes_left -= written;
            _cgi.total_bytes_written += written;
            continue;
        }
        else if (written == -1 && (errno == EAGAIN || errno == EWOULDBLOCK)) {
            return;
        }
        //cleanupcgi
        _cgi.state = CGI_ERROR;
        Client::sendErrorResponse(502); //send 502 Bad Gateway to client because the CGI process could not be written to
        return; //will return to epoll loop or runCgi function if this is the first attempt to write to child
    }
    // Everything was written.
    _client_map.erase(this->_cgi.cgi_stdin);
    Server::remove_from_epoll(this->epoll_fd, _cgi.cgi_stdin);
    closeCgiWritePipe();
}





