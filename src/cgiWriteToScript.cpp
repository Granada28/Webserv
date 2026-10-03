
#include "Server.hpp"

/*
 * Writes the HTTP request body to the CGI child process via the parent output pipe.
 * This function is called when the client sends a POST request with a body.
 * This function can be called from runCGI() on the first attenpt to write the body, 
 * OR from the epoll event loop when the pipe is ready for writing (EPOLLOUT).
 * write function closes fd if body is empty or fully written.
*/
void Server::writeCgi(Client& cli) {
    // Parent must write HTTP req.body (std::string) to Script Child in case of HTTP POST Request)
    // HTTP Request Headers have been passed to Child via envMap
    CgiProcess& cgi = cli.getCgiProcess();
    const std::string& body = cli.getParser().request.body;

    if (cgi.cgi_stdin == -1)
        return;
    if (this->_cgi.cgi_stdin == -1) {
        return;
    }

    size_t left = body.size() - cgi.total_bytes_written;
    size_t chunk = (left < 65536) ? left : 65536;       // cap per event to not overload write call

    ssize_t n = write(
                cgi.cgi_stdin,
                body + cgi.total_bytes_written,
                chunk
            );
    if (n > 0)
        cgi.total_bytes_written += n;  

    if (cgi.total_bytes_written >= body.size())
        unregisterFd(cgi.cgi_stdin);                    // closing gives the script EOF

}





