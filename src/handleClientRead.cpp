#include "../include/Server.hpp"

//to replace Server::handleClient() inside Server.cpp
//important new function: serve_request (where we actually execute the request and get _client_fd epoll ready to respond!
//in order to run, also aply changes to HttpParser files

//this should be a Member Function of server class
void Server::handleClientRead(Client& cli){

  HttpParser& parser = cli.parser;

  char buf[4096] = {0};
  ssize_t bytes = recv(cli._client_fd, buf, sizeof(buf), 0);
  
  // 1. Socket Error / Non-blocking checks
  if (bytes < 0) {
    if (errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR)
      return; // Not ready or interrupted; wait for next epoll/kqueue notification
    remove_client(cli._client_fd);
    return;
  }

  // 2. Client Disconnected (EOF / FIN)
  if(bytes == 0) {
    remove_client(cli._client_fd);
    return;
  }
  // 3. recv sucessfull

  cli.parser.feed(buf, bytes);  //Turn buf into _raw string and start one process loop until PS_COMPLETE

  if(parser.has_error()){
    send_bad_request_error(cli, parser.error_code());
    remove_client(cli);
    return;
  }

  //Parsing Request and Serving Response until _raw is empty
  //Parser process() parses one Request at a time and proceeds only when Request was answered by Server
  while (cli.parser.is_complete()) //Loop because _raw might hold multiple HTTP Requests
  { 
    //disable_read_events(cli._client_fd); //disable EPOLLIN on this ClientSocket
    serve_request(cli); //http request is RFC syntax and format ok. //routing -> Check if Request fits the config rules, location blocks, files exist etc. //Serve CGI or Static BODY

    // If handle_request closed the socket (e.g., Connection: close), stop
    if(cli.is_closed()){
      return;
    }
    cli.parser.reset();// Reset parser state to PS_REQUEST_LINE for the next request, // but retain unconsumed leftover bytes in _raw
    
    if(!cli.parser._raw.empty()){ //parser.has_unparsed_data()
      process();
    }
  }
}

/* Only if we want to distinguish between clean or not clean disconnect
if (bytes == 0) // Client Disconnected or EOF. No valid HTTP Response can happen now, socket needs to be closed
{
  if (parser.is_incomplete()) //Client aborted mid-transmission. Do NOT try to send HTTP data back
  {
    remove_client(cli._client_fd);
    return;
  } 
  else //Clean Disconnect (The Client is Done)
  {
    remove_client(cli._client_fd);
    return;
  }
}
*/