#include "Cgi.hpp"

//to work on!

void CgiState::reset()
{
    // 1. Close open pipe file descriptors
    if (parent_out != -1)
    {
        //close(parent_out);
        parent_out = -1;
    }
    if (parent_in != -1)
    {
        //close(parent_in);
        parent_in = -1;
    }

    // 2. Kill and reap child process if still running
    if (pid > 0)
    {
        int status = 0;
        // WNOHANG: check if it already exited
        pid_t res = waitpid(pid, &status, WNOHANG);
        if (res == 0)
        {
            // Still running (e.g. client disconnected early or CGI timed out)
            //kill(pid, SIGKILL);
            waitpid(pid, &status, 0); // Reap zombie
        }
        pid = -1;
    }

    // 3. Clear string buffers (reclaims memory)
    body_to_write.clear();
    raw_output.clear();
    script_path.clear();
    interpreter_path.clear();

    // 4. Reset primitive tracking variables
    bytes_written = 0;
    is_active = false;
    start_time.tv_sec = 0;
    start_time.tv_nsec = 0;
}