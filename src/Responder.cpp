#include <sstream>

#include "Client.hpp"
#include "Responder.hpp"

static std::string intoToString(long num)
{
    std::ostringstream str1;
    str1 << num;
    return str1.str();
}

/**
 * @brief Outputs the string for the reason if you input the code
 */
std::string Response::getHttpStatusMessage(int statusCode)
{
    switch (statusCode)
    {
        case 100:
            return "Continue";
        case 101:
            return "Switching Protocols";
        case 102:
            return "Processing";
        case 103:
            return "Early Hints";

        case 200:
            return "OK";
        case 201:
            return "Created";
        case 202:
            return "Accepted";
        case 203:
            return "Non-Authoritative Information";
        case 204:
            return "No Content";
        case 205:
            return "Reset Content";
        case 206:
            return "Partial Content";
        case 207:
            return "Multi-Status";
        case 208:
            return "Already Reported";
        case 226:
            return "IM Used";

        case 300:
            return "Multiple Choices";
        case 301:
            return "Moved Permanently";
        case 302:
            return "Found";
        case 303:
            return "See Other";
        case 304:
            return "Not Modified";
        case 305:
            return "Use Proxy";
        case 307:
            return "Temporary Redirect";
        case 308:
            return "Permanent Redirect";

        case 400:
            return "Bad Request";
        case 401:
            return "Unauthorized";
        case 402:
            return "Payment Required";
        case 403:
            return "Forbidden";
        case 404:
            return "Not Found";
        case 405:
            return "Method Not Allowed";
        case 406:
            return "Not Acceptable";
        case 407:
            return "Proxy Authentication Required";
        case 408:
            return "Request Timeout";
        case 409:
            return "Conflict";
        case 410:
            return "Gone";
        case 411:
            return "Length Required";
        case 412:
            return "Precondition Failed";
        case 413:
            return "Content Too Large";
        case 414:
            return "URI Too Long";
        case 415:
            return "Unsupported Media Type";
        case 416:
            return "Range Not Satisfiable";
        case 417:
            return "Expectation Failed";
        case 418:
            return "I'm a Teapot";
        case 421:
            return "Misdirected Request";
        case 422:
            return "Unprocessable Content";
        case 423:
            return "Locked";
        case 424:
            return "Failed Dependency";
        case 425:
            return "Too Early";
        case 426:
            return "Upgrade Required";
        case 428:
            return "Precondition Required";
        case 429:
            return "Too Many Requests";
        case 431:
            return "Request Header Fields Too Large";
        case 451:
            return "Unavailable For Legal Reasons";

        case 500:
            return "Internal Server Error";
        case 501:
            return "Not Implemented";
        case 502:
            return "Bad Gateway";
        case 503:
            return "Service Unavailable";
        case 504:
            return "Gateway Timeout";
        case 505:
            return "HTTP Version Not Supported";
        case 506:
            return "Variant Also Negotiates";
        case 507:
            return "Insufficient Storage";
        case 508:
            return "Loop Detected";
        case 510:
            return "Not Extended";
        case 511:
            return "Network Authentication Required";

        default:
            return "Unknown Status";
    }
}

bool Client::registerEpoll(uint32_t new_event)
{
    struct epoll_event ev;
    std::memset(&ev, 0, sizeof(ev));

    ev.events = new_event | EPOLLERR | EPOLLHUP;
    ev.data.fd = this->_client_fd;

    if (epoll_ctl(this->epoll_fd, EPOLL_CTL_MOD, this->_client_fd, &ev) == -1)
    {
        std::cerr << "[ERROR] epoll_ctl registerEpoll()" << std::endl;
        return false;
    }
    return true;
}

void Client::sendErrorResponse(int statusCode)
{
    //std::cerr << "[ERROR] Generating error response with status code: " << statusCode << std::endl;

    response.reset();

    response.statusCode = intoToString(statusCode);
    response.statusMessage = Response::getHttpStatusMessage(statusCode);

    bool custom = false;
    if (_serverBlock != NULL)
    {
        std::map<int, std::string>::const_iterator it = _serverBlock->error_pages.find(statusCode);
        if (it != _serverBlock->error_pages.end())
        {
            std::string root = _serverBlock->root;
            while (root.size() > 1 && root[root.size() - 1] == '/')
                root.erase(root.size() - 1);
            std::string page = it->second;
            if (!page.empty() && page[0] != '/')
                page = "/" + page;
            std::ifstream file((root + page).c_str(), std::ios::in | std::ios::binary);
            if (file.is_open())
            {
                std::ostringstream ss;
                ss << file.rdbuf();
                response.body = ss.str();
                custom = true;
            }
        }
    }

    if (!custom)
    {
        response.body.reserve(256);
        response.body.append("<html>\r\n<head><title>");
        response.body.append(response.statusCode);
        response.body.append(" ");
        response.body.append(response.statusMessage);
        response.body.append("</title></head>\r\n<body>\r\n<center><h1>");
        response.body.append(response.statusCode);
        response.body.append(" ");
        response.body.append(response.statusMessage);
        response.body.append("</h1></center>\r\n<hr><center>webserv</center>\r\n</"
                             "body>\r\n</html>\r\n");
    }

    response.headers["Content-Type"] = "text/html";
    response.headers["Content-Length"] = intoToString(response.body.size());
    if (statusCode == 405 && _serverBlock != NULL)
    {
        const LocationBlock* loc = ConfigParser::findLocation(*_serverBlock, parser.request.path);
        const std::vector<std::string>* m = (loc && !loc->allowed_methods.empty())
                                                ? &loc->allowed_methods
                                                : &_serverBlock->defaultMethods;
        std::string                     allow;
        for (size_t i = 0; i < m->size(); ++i)
            allow += (i ? ", " : "") + (*m)[i];
        response.headers["Allow"] = allow.empty() ? "GET" : allow;
    }
    if (statusCode == 400 || statusCode == 408 || statusCode == 413 || statusCode == 414 ||
        statusCode == 431 || statusCode == 500 || statusCode == 501 || statusCode == 502 ||
        statusCode == 505)
        this->keep_alive = false;
    response.headers["Connection"] = this->keep_alive ? "keep-alive" : "close";

    response.serialize();
    // std::cout << "[DEBUG] Ready to send error response:\n" <<
    // response.raw_response << std::endl;
    this->registerEpoll(EPOLLOUT);
}

void Client::sendRedirect(int code, const std::string& location)
{
    response.reset();
    response.statusCode = intoToString(code);
    response.statusMessage = Response::getHttpStatusMessage(code);
    response.body = "<html>\r\n<head><title>" + response.statusCode + " " + response.statusMessage +
                    "</title></head>\r\n<body>\r\n<center><h1>" + response.statusCode + " " +
                    response.statusMessage + "</h1></center>\r\n</body>\r\n</html>\r\n";
    response.headers["Location"] = location;
    response.headers["Content-Type"] = "text/html";
    response.headers["Content-Length"] = intoToString(response.body.size());
    response.headers["Connection"] = keep_alive ? "keep-alive" : "close";
    response.serialize();
    this->registerEpoll(EPOLLOUT);
}

// Build status line + headers + body into one std::string raw_response
void Response::serialize() {
	
	raw_response.clear();
    
    // J change: raw_response.reserve(256 + this->body.size());
    // More effiecient memory allocation: reserve enough space for status line + headers + body to avoid multiple reallocations.
    size_t total_size = 15 + statusCode.size() + statusMessage.size() + this->body.size();
    for (std::map<std::string, std::string>::const_iterator it = this->headers.begin();
        it != this->headers.end(); ++it) {
        total_size += it->first.size() + it->second.size() + 4; // ": " + "\r\n"
    }

    raw_response.reserve(total_size);

	raw_response.append("HTTP/1.1 ");
	raw_response.append(statusCode);
	raw_response.append(" ");
	raw_response.append(statusMessage);
	raw_response.append("\r\n");

	for (std::map<std::string, std::string>::const_iterator it = this->headers.begin(); it != this->headers.end(); ++it) {
		raw_response.append(it->first);
		raw_response.append(": ");
		raw_response.append(it->second);
		raw_response.append("\r\n");
	}
	for (size_t i = 0; i < this->set_cookies.size(); ++i) {
		raw_response.append("Set-Cookie: ");
		raw_response.append(this->set_cookies[i]);
		raw_response.append("\r\n");
	}
	raw_response.append("\r\n");
	this->raw_response.append(this->body);
}

void Response::addCookie(const std::string &name, const std::string &value,
                         const std::string &path, int max_age, bool http_only) {
  std::string cookie = name + "=" + value;
  if (!path.empty())
    cookie += "; Path=" + path;
  if (max_age >= 0)
    cookie += "; Max-Age=" + intoToString(max_age);
  if (http_only)
    cookie += "; HttpOnly";
  cookie += "; SameSite=Lax";
  this->set_cookies.push_back(cookie);
}

void Client::applySessionCookies(const std::string &targetPath) {
  const std::string suffix = "index.html";
  if (targetPath.size() < suffix.size() ||
      targetPath.compare(targetPath.size() - suffix.size(), suffix.size(),
                         suffix) != 0)
    return;

  std::string prev = parser.request.getCookie("webserv_visits");
  long visits = prev.empty() ? 0 : std::strtol(prev.c_str(), NULL, 10);
  if (visits < 0)
    visits = 0;
  ++visits;

  response.addCookie("webserv_visits", intoToString(visits), "/", 3600, false);
  response.addCookie("webserv_session", "active", "/", 3600, false);
}

bool Client::mute_socket() {
  struct epoll_event ev;
  std::memset(&ev, 0, sizeof(ev));

  ev.events = EPOLLERR | EPOLLHUP;
  ev.data.fd = this->_client_fd;

  if (epoll_ctl(this->epoll_fd, EPOLL_CTL_MOD, this->_client_fd, &ev) == -1) {
    std::cerr << "[ERROR] epoll_ctl mute failed on fd: " << this->_client_fd
              << std::endl;
    return false;
  }
  // std::cout << "[DEBUG] Client fd " << this->_client_fd << " muted for
  // EPOLLIN events." << std::endl;
  return true;
}


void Response::reset() {
  statusCode.clear();
  statusMessage.clear();
  headers.clear();
  set_cookies.clear();
  if (body.capacity() > 65536)
    std::string().swap(body);
  else
    body.clear();
  if (raw_response.capacity() > 65536)
    std::string().swap(raw_response);
  else
    raw_response.clear();
}

bool Client::cgiCreateResponse() {
	if (!CgiHandler::parseCgiOutput(cgi.cgi_response, cgi.raw_output)) {
		std::cerr << "[ERROR] Failed to parse CGI output." << std::endl;
		return false;
	}
	response.reset();

	size_t body_offset = cgi.cgi_response.body_offset;
	size_t body_len = (body_offset <= cgi.raw_output.size()) ? (cgi.raw_output.size() - body_offset) : 0;

	response.statusCode = intoToString(cgi.cgi_response.cgi_statusCode);
	response.statusMessage =
	  		cgi.cgi_response.cgi_statusMessage.empty()
	      ? Response::getHttpStatusMessage(cgi.cgi_response.cgi_statusCode)
	      : cgi.cgi_response.cgi_statusMessage;

	response.headers = cgi.cgi_response.cgi_headers;
	response.set_cookies = cgi.cgi_response.cgi_set_cookies;
	response.headers.erase("content-length");
	response.headers.erase("connection");

	if (response.headers.find("content-type") == response.headers.end())
		response.headers["content-type"] = "text/html";

	response.headers["content-length"] = intoToString(body_len);

	if (!cgi.cgi_response.cgi_keep_alive)
		keep_alive = false;
	response.headers["connection"] = keep_alive ? "keep-alive" : "close";

	response.serialize(); //serializes the Header variable of response into one string, not including the body yet

	std::string headers;
	headers.swap(response.raw_response);			//temp store Headers headers here

	response.raw_response.swap(cgi.raw_output);		//Swap the CGI Output to be inside raw_response
	response.raw_response.reserve(headers.size() + body_len); // Prevents 2x capacity doubling
	response.raw_response.replace(0, body_offset, headers);
	response.raw_response.resize(headers.size() + body_len);
	
	// 
	// response.serialize();
	// response.raw_response.reserve(response.raw_response.size() + body_len);
	// response.raw_response.append(cgi.raw_output, body_offset, body_len);
	// std::string().swap(cgi.raw_output);


	// std::cout << "[DEBUG] Ready to send http response from cgi output."
	// << "Raw response size:" << response.raw_response.size() << " bytes)"
	// << std::endl
	// << "Cgi response status code: " << response.statusCode << std::endl
	// << "Cgi response keep alive:  " << this->keep_alive << std::endl;
	this->registerEpoll(EPOLLOUT);
	return true;
}
