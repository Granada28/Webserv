#include "Client.hpp"



// void CgiProcess::reset()
// {
//     // 1. Close open pipe file descriptors
//     if (cgi_stdin != -1)
//     {
//         //close(cgi_stdin);
//         cgi_stdin = -1;
//     }
//     if (cgi_stdout != -1)
//     {
//         //close(cgi_stdout);
//         cgi_stdout = -1;
//     }

//     // 2. Kill and reap child process if still running
//     if (pid > 0)
//     {
//         int status = 0;
//         // WNOHANG: check if it already exited
//         pid_t res = waitpid(pid, &status, WNOHANG);
//         if (res == 0)
//         {
//             // Still running (e.g. client disconnected early or CGI timed out)
//             //kill(pid, SIGKILL);
//             waitpid(pid, &status, 0); // Reap zombie
//         }
//         pid = -1;
//     }

//     // 3. Clear string buffers (reclaims memory)
//     body_to_write = NULL;
//     raw_output.clear();
//     script_path.clear();
//     interpreter_path.clear();

//     // 4. Reset primitive tracking variables
//     total_bytes_written = 0;
//     is_active = false;
//     start_time = 0;
// }