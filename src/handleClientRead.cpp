#include "../include/Server.hpp"
#include <dirent.h>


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
//  * Serve index file if it exists in the directory.
//  * If no index file exists and autoindex is enabled, generate and serve a directory listing
//  * If no index file exists and autoindex is disabled, the server denies access (403 Forbidden).
// ────────────────────────────────────────────────────────────────────────
void Server::serve_directory(Client& cli, const std::string& targetPath, const LocationBlock* loc)
{
    std::string dir = targetPath;
    if (dir.empty() || dir[dir.size() - 1] != '/')
        dir += '/';

    // 1. Index file
    if (loc != NULL && !loc->index.empty())
    {
        std::string index_path = dir + loc->index;
        struct stat st;
        if (stat(index_path.c_str(), &st) == 0 && S_ISREG(st.st_mode))
            return this->serve_static_file(cli, index_path);
    }

    // 2. Autoindex
    if (loc != NULL && loc->autoindex)
    {
        DIR* d = opendir(dir.c_str());
        if (d == NULL)
            return cli.sendErrorResponse(errno == EACCES ? 403 : 500);

        std::string uri = cli.parser.request.path;
        if (uri.empty() || uri[uri.size() - 1] != '/')
            uri += '/';

        std::vector<std::string> entries;
        struct dirent* ent;
        while ((ent = readdir(d)) != NULL)
        {
            std::string name = ent->d_name;
            if (name == ".")
                continue;
            struct stat est;
            if (stat((dir + name).c_str(), &est) == 0 && S_ISDIR(est.st_mode))
                name += '/';
            entries.push_back(name);
        }
        closedir(d);
        std::sort(entries.begin(), entries.end());

        std::string body = "<!DOCTYPE html>\n<html>\n<head><title>Index of " + uri
            + "</title></head>\n<body>\n<h1>Index of " + uri + "</h1>\n<hr>\n<ul>\n";
        for (size_t i = 0; i < entries.size(); ++i)
            body += "  <li><a href=\"" + uri + entries[i] + "\">" + entries[i] + "</a></li>\n";
        body += "</ul>\n<hr>\n</body>\n</html>\n";

        cli.response.reset();
        cli.response.statusCode = "200";
        cli.response.statusMessage = "OK";
        cli.response.body = body;
        cli.response.headers["Content-Type"] = "text/html";
        cli.response.headers["Content-Length"] = intoToString(body.size());
        cli.response.headers["Connection"] = cli.keep_alive ? "keep-alive" : "close";
        cli.response.serialize();
        cli.registerEpoll(EPOLLOUT);
        return;
    }

    // 3. Index configured but missing -> 404, otherwise listing forbidden -> 403
    if (loc != NULL && !loc->index.empty())
        return cli.sendErrorResponse(404);
    cli.sendErrorResponse(403);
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

    cli.response.serialize(); // Build raw_response from status line, headers, and body

    std::cout << "[DEBUG] Prepared static file response for client fd: " << cli._client_fd << std::endl;
    std::cout << "[DEBUG] Response size: " << cli.response.raw_response.size() << " bytes" << std::endl;
    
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
      std::cout << "Handling POST/upload: " << cli.targetPath() << std::endl;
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
                _statusCode = 200;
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
        _type = RES_DIRECTORY;   // serve_directory() handles index / autoindex / 403 / 404
        return;
    }

    // --------------------------------------------------
    // 3. Target is a regular file
    // --------------------------------------------------
    if (S_ISREG(st.st_mode))
    {
        
        _statusCode = 200;
        this->static_or_cgi(loc); //check uri extension for .py
        if (_statusCode != 200) {
            _type = RES_ERROR;
            return;
        }
        std::cout << "[DEBUG] File is  of type [0 static, 1 cgi] :" << _type << std::endl;    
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
        return handleDelete(cli);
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
                cli.sendErrorResponse(cli.parser.errorCodeParser() ); // Bad Request
                return;
            }
            continue;// Continue parsing the body.
        }
        
        if (cli.parser.parseState() == PS_COMPLETE)
        {
            std::cout << "[DEBUG] One Request Completly parsed. Serving target uri: " << cli.parser.request.path << std::endl;

            this->handle_request(cli);
			
            // do not continue parsing. Return to this function AFTER response was send
            return; 
        }
        return; // No more data to process; exit the loop.
    }
}


bool Server::handleClientRead(Client& cli)
{
    //std::cout << "[DEBUG] Incoming Request from client fd: " << cli._client_fd << std::endl;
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


