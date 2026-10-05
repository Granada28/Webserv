
#include "Server.hpp"

/*
 * Writes the HTTP request body to the CGI child process via the parent output pipe.
 * This function is called when the client sends a POST request with a body.
 * This function can be called from serve_Cgi() on the first attenpt to write the body, 
 * OR from the epoll event loop when the pipe is ready for writing (EPOLLOUT).
 * write function closes fd if body is empty or fully written.
*/
void Server::writeCgi(Client& cli) {

    const std::string& body = cli.parser.request.body;

    if (cli.cgi.cgi_stdin == -1)
        return;

    size_t left = body.size() - cli.cgi.total_bytes_written;
    size_t chunk = (left < 65536) ? left : 65536;       // cap per event to not overload write call

    ssize_t n = write(
                cli.cgi.cgi_stdin,
                body.c_str() + cli.cgi.total_bytes_written,
                chunk
            );
    if (n > 0)
        cli.cgi.total_bytes_written += static_cast<size_t>(n);  

    if (cli.cgi.total_bytes_written >= body.size())
        cli.cgiUnregisterFd(cli.cgi.cgi_stdin, _cgi_map);                    // closing gives the script EOF

}





