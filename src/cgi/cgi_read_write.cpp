#include "../../include/cgi.hpp"
#include <cstdio>
#include <cerrno>

// ── CgiToHttpResponse ─────────────────────────────────────────────────────
// Converts a parsed CGI response into a full HTTP response struct.
// TODO (Dev 3): implement proper status line, headers, Content-Length etc.
HttpResponse CgiHandler::CgiToHttpResponse(const CgiResponse& cgi_response)
{
    HttpResponse http_response;
    http_response.status_code = cgi_response.statusCode > 0 ? cgi_response.statusCode : 200;
    http_response.status_text = cgi_response.statusMessage;
    http_response.headers     = cgi_response.headers;
    http_response.body        = cgi_response.body;
    return http_response;
}

// ── handleCgiWrite ────────────────────────────────────────────────────────
// Called by epoll loop when parent_out (write end of stdin pipe) is ready.
// Writes the HTTP request body to the CGI child's stdin.
// TODO (Dev 3): implement chunked/non-blocking write logic.
void CgiHandler::handleCgiWrite(Client& cli)
{
    (void)cli;
    // Stub — Dev 3 will implement non-blocking write to cli.cgiState.parent_out
}

// ── handleCgiRead ─────────────────────────────────────────────────────────
// Called by epoll loop when parent_in (read end of stdout pipe) is ready.
// Reads the CGI child's output and accumulates it in cli's output buffer.
// TODO (Dev 3): implement chunked/non-blocking read logic.
void CgiHandler::handleCgiRead(Client& cli)
{
    char     buffer[4096];
    ssize_t  bytes_read;

    while ((bytes_read = read(cli.cgiState.parent_in, buffer, sizeof(buffer))) > 0)
    {
        cli._output_buffer.append(buffer, static_cast<size_t>(bytes_read));
    }
    if (bytes_read < 0 && errno != EAGAIN)
    {
        std::perror("read");
    }
}

// ── readCgiOutput (private helper) ───────────────────────────────────────
std::string CgiHandler::readCgiOutput(int fd)
{
    std::string output;
    char        buffer[4096];
    ssize_t     bytes_read;

    while ((bytes_read = read(fd, buffer, sizeof(buffer))) > 0)
        output.append(buffer, static_cast<size_t>(bytes_read));
    return output;
}
