//#include "test.hpp"


/*
void epollSetupCGI(Client& cli)
bool Server::addToEpoll(int fd, uint32_t events)
bool set_nonblocking(int fd);

/* epollSetupCGI

//Make PIPES non blocking 
//register PIPES them with EPOLL -> NEED ACCESS TO SERVER CLIENT MAP
//Set CGIStatus as active and register CLIENT for active CGI Process
void CgiHandler::epollSetupCGI(Client& cli){


    //Setupepoll for writing HTTP Request to Child

    //Setup epoll for READING output
    set_nonblocking(cli.CgiProcess.cgi_stdout);
    add_to_epoll(cli.CgiProcess.cgi_stdout, EPOLLIN);

    if (cli.parser.request.method == "POST" && !cli.parser.request.body.empty()){
        set_nonblocking(cli.CgiProcess.cgi_stdin);
        add_to_epoll(cli.CgiProcess.cgi_stdin, EPOLLOUT);
    } else { // If GET or empty body, close write end immediately so the child gets EOF on stdin
        
        close(cli.CgiProcess.cgi_stdin);
        cli.CgiProcess.cgi_stdin = -1;
    }
    cli.CgiProcess.is_active = true;
    //cli.CgiProcess.start_time = std::time(NULL);
    // RETURN TO MAIN LOOP. Do not write, do not read here!
    
    //server.active_cgi_clients.push_back(&cli); // Maybe For Fast (timeout) tracking with direct pointer access: std::list<Client*> active_cgi_clients;
}


/* helper EPOLL
bool Server::addToEpoll(int fd, uint32_t events) {
    struct epoll_event ev;
    ev.events = events;
    ev.data.fd = fd; // Just pass the integer FD!

    if (epoll_ctl(this->epoll_fd, EPOLL_CTL_ADD, fd, &ev) == -1) {
        perror("epoll_ctl: add");
        return false;
    }
    return true;
}

/* helper EPOLL
bool set_nonblocking(int fd) {
    if()
    // 1. Retrieve the existing file status flags
    int flags = fcntl(fd, F_GETFL, 0);
    if (flags == -1) {
        // Error handling (e.g., bad fd)
        return false;
    }

    // 2. Add O_NONBLOCK while preserving existing flags
    if (fcntl(fd, F_SETFL, flags | O_NONBLOCK) == -1) {
        return false;
    }

    return true;
}
*/