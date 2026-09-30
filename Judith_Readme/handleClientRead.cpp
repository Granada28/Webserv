#include "../include/Server.hpp"

//to replace Server::handleClient() inside Server.cpp
//important new function: serve_request (where we actually execute the request and get client fd epoll ready to respond)
//in order to run, also amply changes to HttpParser files

//this should be a Member Function of server class
void Server::handleClientRead(Client& cli){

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

  //3. RECV SUCCESFULL, now feed parser

  parser.feed(request.data(), request.size());  //Turn buf into _raw string and start one process loop until PS_COMPLETE
  while (true)
  {
    parser.process();

    if (parser.get_state() == PS_ERROR)    // Fatal parse error
    {
      std::cout << parser.error_code() << '\n';
      std::cout << "Send error response\n";
      return 1;
    }
    if (parser.get_state() == PS_HEADERS_COMPLETE)
    {
      if(!cli.virtual_hosting()){
        std::cout << parser.error_code() << '\n';
        std::cout << "Send error response\n";
        return 1;
      }
      parser.chunked_or_length();
      if (parser.get_state() == PS_ERROR)
      {
          std::cout << parser.error_code() << '\n';
          std::cout << "Send error response\n";
          return 1;
      }
      continue;// Continue parsing the body.
    }
    if (parser.get_state() == PS_COMPLETE)  
    {
      //disable_read_events(cli._client_fd); //disable EPOLLIN on this ClientSocket
      //serve_request(cli); //http request is RFC syntax and format ok. //routing -> Check if Request fits the config rules, location blocks, files exist etc. //Serve CGI or Static BODY

      // if (client.is_closed()) //If handle_request closed the socket (e.g., Connection: close), stop
      //     return;

      // If reset() leaves another complete/incomplete request
      // in _raw, process() will parse it immediately.
      // if (!parser.has_unparsed_data())
      //     break;

      continue;
    }
    break; //wait for new recv if not complete and no error occured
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

bool Client::virtual_hosting(){

std::string hostname = parser.get_hostname();
if(hostname.empty()){
  std::cout << "HOST HEADER ERROR" << std::endl;
  return false;
  // parsing abbrechen, need to set parser state,
}

ServerBlock* selected =
  config.find_server(_server_port, hostname);

if (selected != NULL)
  serverBlock = selected;
  return true;
}