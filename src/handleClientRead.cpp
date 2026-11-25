#include "Autoindex.hpp"
#include "Server.hpp"

// Helper to deduce MIME type from the file path
static std::string get_mime_type(const std::string& path)
{
    size_t dot_pos = path.find_last_of('.');
    if (dot_pos == std::string::npos)
        return "application/octet-stream";

    std::string ext = path.substr(dot_pos);

    if (ext == ".html" || ext == ".htm")
        return "text/html";
    if (ext == ".css")
        return "text/css";
    if (ext == ".js")
        return "application/javascript";
    if (ext == ".json")
        return "application/json";
    if (ext == ".png")
        return "image/png";
    if (ext == ".jpg" || ext == ".jpeg")
        return "image/jpeg";
    if (ext == ".gif")
        return "image/gif";
    if (ext == ".svg")
        return "image/svg+xml";
    if (ext == ".ico")
        return "image/x-icon";
    if (ext == ".pdf")
        return "application/pdf";
    if (ext == ".txt")
        return "text/plain";
    if (ext == ".py")
        return "text/plain";

    return "application/octet-stream";
}

static std::string intoToString(long num)
{
    if (num == 0)
        return "0";

    bool isNegative = false;
    if (num < 0)
    {
        isNegative = true;
        num = -num;
    }

    std::string dest;
    while (num > 0)
    {
        dest.push_back(static_cast<char>('0' + (num % 10)));
        num /= 10;
    }
    if (isNegative)
        dest.push_back('-');

    std::reverse(dest.begin(), dest.end());
    return dest;
}

// ────────────────────────────────────────────────────────────────────────
// Serve index file if it exists in the target directory.
// If no index file exists and autoindex is enabled, generate and serve a
// directory listing. If no index file exists and autoindex is disabled, deny
// access (403 Forbidden).
// ────────────────────────────────────────────────────────────────────────
void Server::serve_directory(Client& cli, const std::string& targetPath, const LocationBlock* loc)
{
    (void)targetPath;
    Autoindex::autoindex_response(cli, loc);
    // std::cout << "[DEBUG] Sent directory response to client fd: " <<
    // cli._client_fd << std::endl;
}

// ────────────────────────────────────────────────────────────────────────
// Convert file into char buffer and setup struct HTTP Response
// ────────────────────────────────────────────────────────────────────────
void Server::serve_static_file(Client& cli, const std::string& targetPath)
{
    struct stat st;
    if (stat(targetPath.c_str(), &st) != 0)
    {
        std::cerr << "[ERROR] Failed to stat file: " << targetPath << std::endl;
        cli.sendErrorResponse(500);
        return;
    }
    size_t file_size = static_cast<size_t>(st.st_size);

    std::ifstream file(targetPath.c_str(), std::ios::in | std::ios::binary);
    if (!file.is_open())
    {
        std::cerr << "[ERROR] Failed to open file: " << targetPath << std::endl;
        cli.sendErrorResponse(500);
        return;
    }

    cli.response.body.resize(file_size);
    if (file_size > 0)
        file.read(&cli.response.body[0], static_cast<std::streamsize>(file_size));
    file.close();

    cli.response.statusCode = "200";
    cli.response.statusMessage = "OK";
    cli.response.headers["Content-Type"] = get_mime_type(targetPath);
    cli.response.headers["Content-Length"] = intoToString(cli.response.body.size());
    cli.response.headers["Connection"] = cli.keep_alive ? "keep-alive" : "close";

    cli.applySessionCookies(targetPath);
    cli.response.serialize();

    // std::cout << "[DEBUG] Prepared static file response for client fd: " <<
    // cli._client_fd << std::endl; std::cout << "[DEBUG] Response size: " <<
    // cli.response.raw_response.size() << " bytes" << std::endl;

    cli.registerEpoll(EPOLLOUT);
}

// ────────────────────────────────────────────────────────────────────────
// Serve the fully inspected resource to the client
// ────────────────────────────────────────────────────────────────────────
void Server::serve_target(Client& cli, ResourceType type, const LocationBlock* loc)
{
    switch (type)
    {
        case RES_STATIC_FILE:
            std::cout << "Serving static file: " << cli.targetPath() << std::endl;
            this->serve_static_file(cli, cli.targetPath());
            break;

        case RES_CGI_SCRIPT:
            std::cout << "Executing CGI script: " << cli.targetPath() << std::endl;
            this->serve_Cgi(cli);
            break;

        case RES_DIRECTORY:
            // std::cout << "[DEBUG] Serving directory: " << cli.targetPath() <<
            // std::endl;
            this->serve_directory(cli, cli.targetPath(), loc);
            break;

        case RES_UPLOAD:
            std::cout << "Handling file upload: " << cli.targetPath() << std::endl;
            this->handlePost(cli, loc);
            break;

        case RES_DELETE:
            // std::cout << "[DEBUG] DELETE Request: " << cli.targetPath() << std::endl;
            this->handleDelete(cli);
            break;

        case RES_POST_PLAIN:
            // std::cout << "[DEBUG] SIMPLE Post Request: " << cli.targetPath() <<
            // std::endl;
            this->handlePlainPost(cli);
            break;

        case RES_ERROR:
            std::cout << "[ERROR] Requested Path was not valid in inspecr_target(). Status: "
                      << cli.statusCode() << " " << std::endl;
            cli.sendErrorResponse(cli.statusCode());
            break;
    }
}

// ────────────────────────────────────────────────────────────────────────
// Get Type of requested Resource and validate file properties
// ────────────────────────────────────────────────────────────────────────
void Client::inspect_target(const LocationBlock* loc, const std::string& target_path)
{
    _type = RES_ERROR;

    if (parser.request.method == "DELETE")
    {
        // std::cout << "[DEBUG] DELETE request received" << std::endl;
        _type = RES_DELETE;
        return;
    }

    if (parser.request.method == "POST" && loc != NULL && !loc->upload_store.empty())
    {
        // std::cout << "[DEBUG] UPLOAD request received" << std::endl;
        struct stat dir_st;
        if (stat(loc->upload_store.c_str(), &dir_st) != 0 || !S_ISDIR(dir_st.st_mode))
        {
            _statusCode = 500;
            return;
        }
        _targetPath = target_path;
        _type = RES_UPLOAD;
        return;
    }

    _targetPath = target_path;
    if (this->check_cgi(loc))
        return;

    if (parser.request.method == "POST")
    {
        _statusCode = 200;
        _type = RES_POST_PLAIN;
        return;
    }

    struct stat st;
    if (stat(target_path.c_str(), &st) != 0)
    {
        // std::cout << "[DEBUG] stat() failed for target path: " << target_path <<
        // std::endl;
        if (errno == ENOENT)
            _statusCode = 404;
        else if (errno == EACCES)
            _statusCode = 403;
        else
            _statusCode = 500;
        return;
    }

    if (S_ISDIR(st.st_mode))
    {
        _statusCode = 200;
        // std::cout << "[DEBUG] Resolved target is a directory: " << target_path <<
        // std::endl;
        _type = RES_DIRECTORY;
        return;
    }

    if (S_ISREG(st.st_mode))
    {
        if (access(target_path.c_str(), R_OK) != 0)
        {
            _statusCode = 403;
            // std::cout << "[DEBUG] File is not accesible 403: " << target_path <<
            // std::endl;
            return;
        }
        _statusCode = 200;
        _type = RES_STATIC_FILE;
        return;
    }

    _statusCode = 403;
}

// ────────────────────────────────────────────────────────────────────────
// Handle one fully parsed Request
// ────────────────────────────────────────────────────────────────────────
void Server::handle_request(Client& cli)
{
    HttpParser::parseKeepAlive(cli.keep_alive, cli.parser.request.headers,
                               cli.parser.request.version);

    const LocationBlock* loc =
        ConfigParser::findLocation(cli.getServerBlock(), cli.getParser().request.path);
    const std::string& method = cli.getParser().request.method;

    if (!cli.is_method_allowed(loc, method))
    {
        std::cout << "[ERROR] Method " << method
                  << " not allowed for location: " << (loc ? loc->path : "NULL") << std::endl;
        cli.sendErrorResponse(405);
        return;
    }
    // std::cout << "[DEBUG] Method " << method << " is allowed for location: "
    // << (loc ? loc->path : "NULL") << std::endl;

    if (loc != NULL && loc->redirect_code != 0)
    {
        cli.sendRedirect(loc->redirect_code, loc->redirect_url);
        return;
    }

    if (cli.parser.request.path == "/session")
    {
        this->handleSession(cli);
        return;
    }

    if (!cli.get_target_path(loc))
    {
        cli.sendErrorResponse(500);
        return;
    }
    // std::cout << "[DEBUG] Resolved target path: " << cli.targetPath() <<
    // std::endl;

    cli.inspect_target(loc, cli.targetPath());
    // std::cout << "[DEBUG] Request type: " << cli.getResourceType()
    // << ". (0 Static,1 CGI, 2 Directory, 3 Upload 4 Delete ||5 Error" << std::endl;

    this->serve_target(cli, cli.getResourceType(), loc);
}

// ────────────────────────────────────────────────────────────────────────
// RECV AND PARSE CLIENT REQUEST
// ────────────────────────────────────────────────────────────────────────
void Server::process_input_buffer(Client& cli)
{
    while (true)
    {
        cli.parser.process(cli._client_fd);

        if (cli.parser.parseState() == PS_ERROR)
        {
            std::cerr << "[ERROR] HTTP Request Parsing Failed at Request Line" << std::endl;
            std::cout << "[ERROR] Send error response\n";
            if (cli.parser.errorCodeParser() == 413)
                cli.discard_request_body = true;
            cli.sendErrorResponse(cli.parser.errorCodeParser());
            return;
        }

        if (cli.parser.parseState() == PS_HEADERS_COMPLETE)
        {
            if (!cli.virtual_hosting())
            {
                std::cerr << "[ERROR] HTTP Request Parsing Failed at Virtual Hosting" << std::endl;
                cli.sendErrorResponse(400);
                return;
            }
            cli.parser.chunked_or_length();
            if (cli.parser.parseState() == PS_ERROR)
            {
                std::cerr << "[ERROR] HTTP Request Parsing Failed at Chunked or Length"
                          << std::endl;
                if (cli.parser.errorCodeParser() == 413)
                    cli.discard_request_body = true;
                cli.sendErrorResponse(cli.parser.errorCodeParser());
                return;
            }
            continue;
        }

        if (cli.parser.parseState() == PS_COMPLETE)
        {
            // std::cout << "[DEBUG] Fully Received and parsed a new request: " <<
            // std::endl;
            this->handle_request(cli);
            return;
        }
        return;
    }
}

bool Server::handleClientRead(Client& cli)
{
    static char buf[CLIENT_BUFFER_SIZE];
    ssize_t     rval = recv(cli._client_fd, buf, CLIENT_BUFFER_SIZE, 0);

    if (rval <= 0)
    {
        Server::remove_client(cli._client_fd);
        return false;
    }

    cli._last_activity.tv_sec = timestamp().tv_sec;
    if (cli.discard_request_body)
        return true;

    if (cli.cgi.state == CGI_RUNNING || !cli.response.raw_response.empty())
    {
        cli.parser.feed(buf, static_cast<size_t>(rval));
        return true;
    }

    cli.parser.feed(buf, static_cast<size_t>(rval));
    this->process_input_buffer(cli);
    return true;
}
