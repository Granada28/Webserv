Rule of thumb

Situation	                                    | Where it's handled 
                                                |
CGI pipe finished normally                      |
(read returns 0, body fully written)	        | Inside the function: close that pipe
                                                |
CGI-specific failure (read/write returns -1,    | Inside the function: close both pipes, kill/reap the child, queue a 500/502 response
CGI crashed, broken pipe)	                    |
                                                |
Unrecoverable (can't even queue a response,     | Throw, and the event loop's catch calls remove_client(client_fd)
epoll_ctl fails, bad_alloc)	                    |