#include "../../include/cgi.hpp"

//Still need to figure where to put this
//When do i Write to the child Script Process?

// AI: When epoll reports that cli->cgi.parent_out is ready for writing (EPOLLOUT), that is when you write in chunks:



