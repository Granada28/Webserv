#include "../include/Server.hpp"
#include "Autoindex.hpp"


// Helper to deduce MIME type from the file path
static std::string get_mime_type(const std::string& path)
{
    size_t dot_pos = path.find_last_of('.');
    if (dot_pos == std::string::npos)
        return "application/octet-stream";

    std::string ext = path.substr(dot_pos);

    if (ext == ".html" || ext == ".htm") return "text/html";
    if (ext == ".css")                   return "text/css";
    if (ext == ".js")                    return "application/javascript";
    if (ext == ".json")                  return "application/json";
    if (ext == ".png")                   return "image/png";
    if (ext == ".jpg" || ext == ".jpeg") return "image/jpeg";
    if (ext == ".gif")                   return "image/gif";
    if (ext == ".svg")                   return "image/svg+xml";
    if (ext == ".ico")                   return "image/x-icon";
    if (ext == ".pdf")                   return "application/pdf";
    if (ext == ".txt")                   return "text/plain";
    if (ext == ".py")                    return "text/plain";

    return "application/octet-stream";
}


static std::string intoToString(long num) {
    if (num == 0)
        return "0";

    bool isNegative = false;
    if (num < 0) {
        isNegative = true;
        num = -num; // Safe because parameter is promoted to 'long'
    }

    std::string dest;
    while (num > 0) {
        dest.push_back(static_cast<char>('0' + (num % 10)));
        num /= 10;
    }
    if (isNegative) {
        dest.push_back('-');
    }

    std::reverse(dest.begin(), dest.end());
    return dest;
}


// ────────────────────────────────────────────────────────────────────────  
//  * Currently hardcoded to answer localhost:9001 Need more logic:
//  * Serve index file if it exists in the root directory.
//  * If no index file exists and autoindex is enabled, generate and serve a directory listing
//  * If no index file exists and autoindex is disabled, the server denies access (403 Forbidden).
// ────────────────────────────────────────────────────────────────────────
void Server::serve_directory(Client& cli, const std::string& targetPath, const LocationBlock* loc)
{
   // hardcoded for now, cause this is complex, including autoindex
    (void)targetPath;
    (void)loc;
    Autoindex::autoindex_response(cli, loc);

    // 1. Hardcoded HTML body
    // std::string body = 
    //     "<!DOCTYPE html>\n"
    //     "<html>\n"
    //     "<head>\n"
    //     "  <title>Webserv Test</title>\n"
    //     "  <link rel=\"icon\" href=\"data:,\">\n"
    //     "</head>\n" 
    //     "<body>\n"
    //     "  <h1>Hello from webserv serve_directory!</h1>\n"
    //     "  <p>Path requested: " + cli.parser.request.path + "</p>\n"
    //     "  <p>Target path on disk: " + cli.targetPath() + "</p>\n"
    //     "</body>\n"
    //     "</html>\n";

    // 2. Build HTTP/1.1 response string
    // std::ostringstream response;
    // response << "HTTP/1.1 200 OK\r\n";
    // response << "Content-Type: text/html\r\n";
    // response << "Content-Length: " << body.size() << "\r\n"; //response << "Connection: keep-alive\r\n";
    // response << "Connection: close\r\n";// Closes connection so the browser renders immediately
    // response << "\r\n";
    // response << body;

    // std::string res_str = response.str();
    // cli.response.raw_response = res_str;
    // cli.response.is_ready = true; //this is just here as an example to test respond
    // this->respond(cli);

    // 3. Send raw response to the client socket (using cli.fd or whatever your socket member is named)
    // this->respond(cli);

    // send(cli._client_fd, res_str.c_str(), res_str.size(), 0);
    std::cout << "[DEBUG] Sent directory response to client fd: " << cli._client_fd << std::endl;
    
    // 4. Clean up connection for testing
    // Remove from epoll and close socket so the browser stops its loading spinner
    //epoll_ctl(this->_epoll_fd, EPOLL_CTL_DEL, cli._client_fd, NULL);
    // close(cli._client_fd);
    // this->_client_map.erase(cli._client_fd);
}

// ────────────────────────────────────────────────────────────────────────
//  Convert file into char buffer and setup struct HTTP Response
// ────────────────────────────────────────────────────────────────────────
void Server::serve_static_file(Client& cli, const std::string& targetPath)
{
    // 1. Get file size directly via stat
    struct stat st;
    if (stat(targetPath.c_str(), &st) != 0){
        std::cerr << "[ERROR] Failed to stat file: " << targetPath << std::endl;
        cli.sendErrorResponse(500); // Internal Server Error
        return;
    }
    size_t file_size = static_cast<size_t>(st.st_size);

    // 2. Open file in binary mode
    std::ifstream file(targetPath.c_str(), std::ios::in | std::ios::binary);
    if (!file.is_open()){
        std::cerr << "[ERROR] Failed to open file: " << targetPath << std::endl;
        cli.sendErrorResponse(500); // Internal Server Error
        return;
    }
    // 3. Read directly into cli.response.body using the known size
    cli.response.body.resize(file_size);
    if (file_size > 0){
        file.read(&cli.response.body[0], static_cast<std::streamsize>(file_size));
    }
    file.close();

    // 4. Set Status Line
    cli.response.statusCode = "200";
    cli.response.statusMessage = "OK";

    // 5. Populate Headers
    cli.response.headers["Content-Type"] = get_mime_type(targetPath);
    cli.response.headers["Content-Length"] = intoToString(cli.response.body.size());
    
    // Respect Keep-Alive or connection close policy
    if(cli.keep_alive)
        cli.response.headers["Connection"] = "keep-alive";
    else
        cli.response.headers["Connection"] = "close";

    cli.applySessionCookies(targetPath);
    cli.response.serialize(); // Build raw_response from status line, headers, and body

    std::cout << "[DEBUG] Prepared static file response for client fd: " << cli._client_fd << std::endl;
    std::cout << "[DEBUG] Response size: " << cli.response.raw_response.size() << " bytes" << std::endl;
    // std::cout << "[DEBUG] Raw response: " << cli.response.raw_response << std::endl;

    //exit(0); // For testing, exit after sending the response. In production, you would return to the event loop.
    
    // this->respond(cli);
    //replaced send with respond, static file isnt implemented yet so test whether it actualyl properly works
    // send(cli._client_fd, cli.response.raw_response.c_str(), cli.response.raw_response.size(), 0);

    // // In an event-driven server (epoll/kqueue/select):
    // // Append to client's send buffer rather than blocking on send() directly:
    // epoll_event event;
    // event.events = EPOLLOUT | EPOLLET; // Edge-triggered write
    // event.data.fd = cli._client_fd;
    // // Add the client to the epoll set
    // epoll_ctl(this->_epoll_fd, EPOLL_CTL_ADD, cli._client_fd, &event);
    // Turn on EPOLLOUT for this client so your main loop sends it when writable
    
    // return to epoll event loop with client fd registered for EPOLLOUT to send the response
    // at this point, we dont want to recv any more data from the client! only serve epollout events
    cli.registerEpoll(EPOLLOUT);

}


// ────────────────────────────────────────────────────────────────────────
//  Serve the fully inspected resource to the client
// ────────────────────────────────────────────────────────────────────────
void Server::serve_target(Client& cli, ResourceType type, const LocationBlock* loc)
{

  switch (type) { 
    case RES_STATIC_FILE:
      std::cout << "Serving static file: " << cli.targetPath() << std::endl;
      this->serve_static_file(cli, cli.targetPath());
      break;

    case RES_CGI_SCRIPT:
      std::cout << "Executing CGI script: " << cli.targetPath() << std::endl;
      this->serve_Cgi(cli); //serve_Cgi() will handle the CGI execution and response generation
      break;

    case RES_DIRECTORY:
      std::cout << "[DEBUG] Serving directory: " << cli.targetPath() << std::endl;
      this->serve_directory(cli, cli.targetPath(), loc);
      break;
    case RES_UPLOAD:
      std::cout << "Handling file upload: " << cli.targetPath() << std::endl;
    //   handle_upload(cli, target_path, loc);
      this->handlePost(cli, loc);
      break;

    case RES_ERROR:
      std::cout << "[ERROR] Requested Path was not valid in inspecr_target(). Status: " 
                << cli.statusCode() << " " << std::endl;
      cli.sendErrorResponse(cli.statusCode());
      break; // inspect_targetalready set error response (e.g., 404, 405) or redirect
  }
}


// ────────────────────────────────────────────────────────────────────────
//  Get Type of requested Resource and validate file properties
// ────────────────────────────────────────────────────────────────────────
void Client::inspect_target(const LocationBlock* loc, const std::string& target_path)
{
    // decide what fiile type target is
   // check if rules in loc block are sufficient to allow the request to be processed
   // if not, set Resourcetype to Err and send response 

    struct stat st; //very usefullinux 

    // Default state
    _type = RES_ERROR;

    // --------------------------------------------------
    // 0. POST: CGI (by extension) or upload / plain body
    // --------------------------------------------------
    if (parser.request.method == "POST")
    {
        _targetPath = target_path;
        _statusCode = 200;
        this->static_or_cgi(loc);
        if (_type == RES_CGI_SCRIPT || _statusCode != 200)
        {
            if (_type != RES_CGI_SCRIPT)
                _type = RES_ERROR;
            return;
        }
        _type = RES_UPLOAD;
        return;
    }

    // --------------------------------------------------
    // 1. Check that the target exists / is accessible
    // --------------------------------------------------
    if (stat(target_path.c_str(), &st) != 0)
    {
        std::cout << "[DEBUG] stat() failed for target path: " << target_path << std::endl;
        
        if (errno == ENOENT){           // File or directory does not exist
            // === UPLOAD HANDLING ===
            // If the target doesn't exist, but it's a POST/PUT and upload is permitted
            // (e.g. loc->upload_enable or non-empty loc->upload_store)
            if ((parser.request.method == "POST" || parser.request.method == "PUT") 
                && loc != NULL && !loc->upload_store.empty()) // adjust to your LocationBlock member
            {
                // _statusCode = 201;
                _targetPath = target_path;
                _type = RES_UPLOAD;
                return;
            }
            else
              _statusCode = 404;
        }
        else if (errno == EACCES){      // Permission denied
            _statusCode = 403;
        }
        else{ // Unexpected filesystem error
            _statusCode = 500;
        }
        return; //with PS ERROR Code
    }
    // --------------------------------------------------
    // 2. Target is a directory
    // --------------------------------------------------
    if (S_ISDIR(st.st_mode))
    {
        _statusCode = 200;
        std::cout << "[DEBUG] Resolved target is a directory: " << target_path << std::endl;
        //need to add logic here to check if index file exists in directory, if not, check autoindex, if not, send 403 forbidden
        // === TRAILING SLASH REDIRECT ===
        // ===  DIRECTORY INDEX CHECK ===
        // If no index file was found, verify if autoindex is permitted
        // No index file and autoindex is OFF -> 403 Forbidden
        _type = RES_DIRECTORY;
        return;
    }

    // --------------------------------------------------
    // 3. Target is a regular file
    // --------------------------------------------------
    if (S_ISREG(st.st_mode))
    {
        _statusCode = 200;
        this->static_or_cgi(loc); //check uri extension for .py
        std::cout << "[DEBUG] File is  of type [0 static, 1 cgi] :" << _type << std::endl;
        if (_statusCode != 200) {
            _type = RES_ERROR;
            return;
        }
        if(_type != RES_CGI_SCRIPT){
          // need to add logic here to check if file is readable, if not, send 403 forbidden
          _type = RES_STATIC_FILE;
        }
        return; //with PS ERROR Code
    }

    // --------------------------------------------------
    // 4. Anything else
    // --------------------------------------------------
    // Socket, FIFO, device, etc.
    // send_response(*this, parser.request.statusCode); //403 forbidden
    _statusCode = 403;
    return; //with PS ERROR Code
}


// ────────────────────────────────────────────────────────────────────────
//  Handle one fully parsed Request
// ────────────────────────────────────────────────────────────────────────
void Server::handle_request(Client& cli)
{
    HttpParser::parseKeepAlive(cli.keep_alive, cli.parser.request.headers); //no need to parse this earlier. 

    const LocationBlock* loc = ConfigParser::findLocation(cli.getServerBlock(), cli.getParser().request.path); //If an incoming request matches no locatio`n block, return NULL and use server level root and methods
    const std::string& method = cli.getParser().request.method;

    if (!cli.is_method_allowed(loc, method)) {
        std::cout << "[ERROR] Method " << method << " not allowed for location: " << (loc ? loc->path : "NULL") << std::endl;
        cli.sendErrorResponse(405); // Method Not Allowed
        return;
    }
    std::cout << "[DEBUG] Method " << method << " is allowed for location: " << (loc ? loc->path : "NULL") << std::endl;

    // 0. Redirection (return 301 /new-path;)
    if (loc != NULL && loc->redirect_code != 0) {
        cli.sendRedirect(loc->redirect_code, loc->redirect_url);
        return;
    }
    
    // 1. Routing. Check Uri path against servers{} location blocks in config file
    if (!cli.get_target_path(loc)){
        cli.sendErrorResponse(500); // Internal Server Error
        return; 
    }
    std::cout << "[DEBUG] Resolved target path: " << cli.targetPath() << std::endl;

    if (method == "DELETE"){
        std::cout << "[DEBUG] DELETE request received" << std::endl;
        this->handleDelete(cli);
        return;
    }

    // 2. Resolve filesystem object
    cli.inspect_target(loc, cli.targetPath()); 
    std::cout << "[DEBUG] Request type: " << cli.getResourceType() << ". (0 Static,1 CGI, 2 Directory,3 Handeled||Error" << std::endl;
    
    this->serve_target(cli, cli.getResourceType(), loc);
}


// ────────────────────────────────────────────────────────────────────────
//  RECV AND PARSE CLIENT REQUEST
// ────────────────────────────────────────────────────────────────────────

void Server::process_input_buffer(Client& cli){

	while (true)
    {
        cli.parser.process();

        if (cli.parser.parseState() == PS_ERROR)
        {
            std::cerr << "[ERROR] HTTP Request Parsing Failed at Request Line" << std::endl;
            std::cout << "[ERROR] Send error response\n";
            if (cli.parser.errorCodeParser() == 413) {
                cli.discard_request_body = true;
            }
            cli.sendErrorResponse(cli.parser.errorCodeParser());
            return;
        }

        if (cli.parser.parseState() == PS_HEADERS_COMPLETE)
        {
            if(!cli.virtual_hosting()){
                std::cout << cli.parser.errorCodeParser() << '\n';
                std::cerr << "[ERROR] HTTP Request Parsing Failed at Virtual Hosting" << std::endl;
                cli.sendErrorResponse(400); // Bad Request
                return;
            }
            {
                const LocationBlock* loc = ConfigParser::findLocation(cli.getServerBlock(), cli.parser.request.path);
                if (loc != NULL && loc->client_max_body_size > 0)
                    cli.parser.setMaxBodySize(loc->client_max_body_size);
            }
            cli.parser.chunked_or_length();
            if (cli.parser.parseState() == PS_ERROR){
                std::cerr << "[ERROR] HTTP Request Parsing Failed at Chunked or Length" << std::endl;
                if (cli.parser.errorCodeParser() == 413) {
                    cli.discard_request_body = true;
                }
                cli.sendErrorResponse(cli.parser.errorCodeParser() ); // Bad Request
                return;
            }
            continue;// Continue parsing the body.
        }
        
        if (cli.parser.parseState() == PS_COMPLETE)
        {
            this->handle_request(cli);
            // Do not reset parser here: CGI / HEAD responses still need request data until respond() finishes.
            return;
        }
        return; // No more data to process; exit the loop.
    }
}


bool Server::handleClientRead(Client& cli)
{
    static char buf[CLIENT_BUFFER_SIZE];
	ssize_t rval = recv(cli._client_fd, buf, CLIENT_BUFFER_SIZE, 0);

  	if (rval <= 0) {
        //  Socket Error / Client Disconnected (EOF / FIN)
        Server::remove_client(cli._client_fd);
		return false;
	}
    else{   
        //RECV SUCCESFULL, now feed parser, possibly multiple requests or partial requests in buffer
        cli._last_activity.tv_sec = timestamp().tv_sec;
        if (cli.discard_request_body) {
            return true; // Drain mode: drop incoming bytes, connection will be closed
        }
        if (cli.cgi.state == CGI_RUNNING || !cli.response.raw_response.empty()) {
            cli.parser.feed(buf, static_cast<size_t>(rval)); // pipelined data, processed after the current response
            return true;
        }
        cli.parser.feed(buf, static_cast<size_t>(rval));
        this->process_input_buffer(cli);
		return true;
    }  
	
}


