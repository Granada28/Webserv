#include "Cgi.hpp"
#include "../Client.hpp"
#include <fcntl.h>

// called from cgi_execute to convert the cgi response into a full http response
// add status line, Content-Length: Header, Connection: Header
// error checking of cgi output happens here aswell
// HttpResponse CgiHandler::CgiToHttpResponse(const CgiResponse& cgi_response)
// {
//     HttpResponse http_response;
//     (void)cgi_response;
//     std::string status_line = "HTTP/1.1 200 OK\r\n"; // default

//     return http_response;
// }


// void CgiHandler::writeCgi(Client& cli){
//     // Parent must write HTTP req.body (std::string) to Script Child in case of HTTP POST Request)
//     // HTTP Request Headers have been passed to Child via envMap

//     cli.cgiState.bytes_written = 0;
//     const char* buf = cli.parser._req.body.data();
//     size_t bytes_left = cli.parser._req.body.size();
//     size_t total_written = 0;

//     while (bytes_left > 0) {
//         ssize_t written = write(cli.cgiState.parent_out, buf + total_written, bytes_left);
//         if (written <= 0) {
//             //close all pipes, delete their epoll
//             //register client fd for EPOLLOUT
//             //write HTTP Response to CLIENT FD =  trigger handleClientWrite()
//         }
//         total_written += written;
//         bytes_left -= written;
//     }
//     if(bytes_left == 0){
//         //close parent_out pipe, delete their epoll
//         //closing pipe meand Child has complete input and can now run.
//         //function needs to return safely
//     }
// }


//called from cgi_execute
//reads Scripts output from the pipe chunkwise in raw bytes
//if ouput is complete (read()=0) this function parses the Output
// void CgiHandler::readCgi(Client& cli)
// {
//     char buffer[4096]; // Read in chunks of 4 KB
//     ssize_t bytes_read;

//     // --- DIAGNOSTIC PROBE BEFORE READ ---
//     int fd = cli.cgiState.parent_in;
//     int flags = fcntl(fd, F_GETFL);

//     std::cerr << "\n========== [DEBUG readCgi ENTRY] ==========" << std::endl;
//     std::cerr << "Target FD value: " << fd << std::endl;

//     if (flags == -1) {
//         std::cerr << "fcntl(F_GETFL) FAILED! FD is INVALID / CLOSED!" << std::endl;
//         std::cerr << "  -> errno: " << errno << " (" << strerror(errno) << ")" << std::endl;
//     } else {
//         std::cerr << "FD is VALID. Flags: " << flags;
//         if (flags & O_NONBLOCK) std::cerr << " [O_NONBLOCK is ON]";
//         else                    std::cerr << " [BLOCKING mode]";
//         std::cerr << std::endl;
//     }
//     // Reset errno prior to reading
//     errno = 0;
//     std::cerr << "===========================================\n" << std::endl;

    
//     // Loop until EOF (0) or error / non-blocking drain (-1)
//     //int test = read(cli.cgiState.parent_in, buffer, sizeof(buffer));
//    // std::cout << test << std::endl;
//     while ((bytes_read = read(cli.cgiState.parent_in, buffer, sizeof(buffer))) > 0) {
//         // Appends raw bytes safely, preserving null bytes (\0) for binary output (e.g. images)
//         // ❗ 🚧
//         std::cout << "[DEBUG] read() fetched " << bytes_read << " bytes:" << std::endl;
//         // ❗ 🚧
//         cli.cgiState.raw_output.append(buffer, static_cast<size_t>(bytes_read));
//     }
//     printf("Reading child finished\n");

//     // --- POST-READ DIAGNOSTIC ---
//     std::cerr << "[readCgi] Loop exited with bytes_read = " << bytes_read << std::endl;

//     if (bytes_read == 0) {
//         std::cerr << "Result: EOF reached cleanly (Pipe write-end closed by child).\n" << std::endl;
//     } else if (bytes_read < 0) {
//         int saved_errno = errno;
//         std::cerr << "Result: read() ERROR!" << std::endl;
//         std::cerr << "  -> raw errno: " << saved_errno << std::endl;
//         std::cerr << "  -> strerror:  " << strerror(saved_errno) << std::endl;

//         switch (saved_errno) {
//             case EBADF:
//                 std::cerr << "  -> DIAGNOSIS: EBADF (Bad file descriptor). The fd " << fd 
//                           << " is either closed, negative, or never opened properly.\n";
//                 break;
//             case EAGAIN: // or EWOULDBLOCK
//                 std::cerr << "  -> DIAGNOSIS: EAGAIN / EWOULDBLOCK. The FD is non-blocking "
//                           << "and there are zero bytes available in the pipe buffer.\n";
//                 break;
//             case EINTR:
//                 std::cerr << "  -> DIAGNOSIS: EINTR. The read() call was interrupted by a signal.\n";
//                 break;
//             case EIO:
//                 std::cerr << "  -> DIAGNOSIS: EIO. Low-level I/O hardware or driver failure.\n";
//                 break;
//             case EISDIR:
//                 std::cerr << "  -> DIAGNOSIS: EISDIR. The FD refers to a directory, not a pipe.\n";
//                 break;
//             default:
//                 std::cerr << "  -> DIAGNOSIS: Unexpected errno encountered.\n";
//                 break;
//         }
//     }


//     std::cout << cli.cgiState.raw_output << std::endl;

//     if(bytes_read < 0 && (errno != EAGAIN || errno != EWOULDBLOCK || errno != EINTR)){
//         printf("Error inside readCGI\n");
//         //send Error Response
//     }

// }


    // Child finished output (EOF) bytes read = 0
        // --- A. Unregister and close the pipe cli.cgiState.parent_in ---
        // --- B. Reap the child process ---

        // int exit_status = 0;
        // waitpid(cli.cgiState.pid, &exit_status, WNOHANG);
        // cli.cgiState.is_active = false;
        // // --- C. Parse output into HTTP response ---
        // if (WIFEXITED(exit_status) && WEXITSTATUS(exit_status) != 0) {// Script crashed or exited with error
        //     send Error Response;
        //} else {
            // Build proper HTTP/1.1 200 OK + CGI headers + CGI body

            //if(CgiHandler::parseCgiOutput(cli))

