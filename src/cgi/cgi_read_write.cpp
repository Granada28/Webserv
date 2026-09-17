#include "../../include/cgi.hpp"

// called from cgi_execute to convert the cgi response into a full http response
// add status line, Content-Length: Header, Connection: Header
// error checking of cgi output happens here aswell
HttpResponse CgiHandler::CgiToHttpResponse(const CgiResponse& cgi_response)
{
    HttpResponse http_response;
    
    std::string status_line = "HTTP/1.1 200 OK\r\n"; // default

    return http_response;
}


void CgiHandler::handleCgiWrite(const Client& cli){

}


//called from cgi_execute
//reads Scripts output from the pipe chunkwise in raw bytes
void CgiHandler::handleCgiRead(const Client& cli)
{
    std::string output;
    char buffer[4096]; // Read in chunks of 4 KB
    ssize_t bytes_read;
    
    // Loop until read() returns 0 (EOF) or -1 (error)
    while ((bytes_read = read(client.pipe_, buffer, sizeof(buffer))) > 0) {
        output.append(buffer, bytes_read); //handles binary safety internally (it does not stop at null \0 bytes if you provide the length (bytes_read)).
    }
    if (bytes_read < 0) {
        perror("read");   // Handle read error ?
    }
    return output;
}


