#include "Client.hpp"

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

void Client::sendErrorResponse(int statusCode) {
    std::cerr << "[ERROR] Generating error response with status code: " 
              << statusCode << std::endl;

    // 1. Reset member response data
    response.reset();

    // 2. Set status line details
    response.statusCode = intoToString(statusCode);
    response.statusMessage = Response::getHttpStatusMessage(statusCode);

    // 3. Build default error HTML body
    response.body.reserve(256);
    response.body.append("<html>\r\n<head><title>");
    response.body.append(response.statusCode);
    response.body.append(" ");
    response.body.append(response.statusMessage);
    response.body.append("</title></head>\r\n<body>\r\n<center><h1>"); 
    response.body.append(response.statusCode);
    response.body.append(" ");
    response.body.append(response.statusMessage);
    response.body.append("</h1></center>\r\n<hr><center>webserv</center>\r\n</body>\r\n</html>\r\n");

    // 4. Set required headers
    response.headers["Content-Type"] = "text/html";
    response.headers["Content-Length"] = intoToString(response.body.size());
    response.headers["Connection"] = "close";

    // 5. Serialize and transmit
    response.serialize(); //add status line and convert response to std::string to raw_response
    std::cout << "[DEBUG] Ready to send error response:\n" << response.raw_response << std::endl;
    //sendResponse();
}

// Build status line + headers + body into one std::string raw_response
void Response::serialize() {
    // Set is_ready = true
    raw_response.clear();
    raw_response.reserve(256 + this->body.size());

    // Status Line
    raw_response.append("HTTP/1.1 ");
    raw_response.append(statusCode);
    raw_response.append(" ");
    raw_response.append(statusMessage);
    raw_response.append("\r\n");

    // Headers into strings
    for (std::map<std::string, std::string>::const_iterator it = this->headers.begin();
         it != this->headers.end(); ++it) {
        raw_response.append(it->first);
        raw_response.append(": ");
        raw_response.append(it->second);
        raw_response.append("\r\n");
    }
    raw_response.append("\r\n");
    this->raw_response.append(this->body); //will appen ""if empty body, which is fine  // Optional Memory Optimization: Free this->body's memory now that raw_response owns the bytes.
}

void Response::reset() {
    statusCode.clear();
    statusMessage.clear();
    headers.clear();
    body.clear();
    raw_response.clear();
    bytes_sent = 0;
    is_ready = false;
    is_complete = false;
}

std::string Response::getHttpStatusMessage(int statusCode) {
    switch (statusCode) {
        case 200: return "OK";
        //case 201: return "Created";
        //case 204: return "No Content";
        // case 301: return "Moved Permanently";
        // case 302: return "Found";
        case 400: return "Bad Request";
        case 403: return "Forbidden";
        case 404: return "Not Found";
        case 405: return "Method Not Allowed";
        case 413: return "Payload Too Large";
        case 500: return "Internal Server Error";
        case 502: return "Bad Gateway";
        case 504: return "Gateway Timeout";
        case 505: return "HTTP Version Not Supported";
        default:  return "Unknown Status";          
    }
}


void Client::handle_cgi_response(){

    if(CgiHandler::isValidCgiOutput(_cgi.raw_output, _cgi.cgi_response, *this))
    {
        std::cout << "===========CGI OUTPUT=================\n";
        std::cout << "CGI Output parsed successfully." << std::endl;
        std::cout << "CGI Status Code: " << _cgi.cgi_response.cgi_statusCode << std::endl;
        std::cout << "CGI Status Message: " << _cgi.cgi_response.cgi_statusMessage << std::endl;
        std::cout << "CGI Headers:" << std::endl;
        for (std::map<std::string, std::string>::const_iterator it = _cgi.cgi_response.cgi_headers.begin(); it != _cgi.cgi_response.cgi_headers.end(); ++it)
        {
            std::cout << "  " << it->first << ": " << it->second << std::endl;
        }
        std::cout << "[DEBUG] CGI Body: " << _cgi.cgi_response.cgi_body << std::endl;     
        //send HTTP Response to client
    }
    else
    {
        std::cout << "[ERROR]  Failed to parse CGI output." << std::endl;
        //send Error Response;
    }
}