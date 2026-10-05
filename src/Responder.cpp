/* ************************************************************************** */
/*                                                                            */
/*                                                        :::      ::::::::   */
/*   Responder.cpp                                      :+:      :+:    :+:   */
/*                                                    +:+ +:+         +:+     */
/*   By: tanschpe <tanschpe@student.42wolfsburg.    +#+  +:+       +#+        */
/*                                                +#+#+#+#+#+   +#+           */
/*   Created: 2026/09/22 20:54:22 by tanschpe          #+#    #+#             */
/*   Updated: 2026/09/29 20:47:09 by tanschpe         ###   ########.fr       */
/*                                                                            */
/* ************************************************************************** */

#include "Responder.hpp"
#include "Client.hpp"

/**
 * @brief Outputs the string for the reason if you input the code
 */
std::string Responder::reasoner(int status)
{
	switch (status)
	{
		// 1xx — Informational
		case 100: return "Continue";
		case 101: return "Switching Protocols";
		case 102: return "Processing";
		case 103: return "Early Hints";

		// 2xx — Success
		case 200: return "OK";
		case 201: return "Created";
		case 202: return "Accepted";
		case 203: return "Non-Authoritative Information";
		case 204: return "No Content";
		case 205: return "Reset Content";
		case 206: return "Partial Content";
		case 207: return "Multi-Status";
		case 208: return "Already Reported";
		case 226: return "IM Used";

		// 3xx — Redirection
		case 300: return "Multiple Choices";
		case 301: return "Moved Permanently";
		case 302: return "Found";
		case 303: return "See Other";
		case 304: return "Not Modified";
		case 305: return "Use Proxy";
		case 307: return "Temporary Redirect";
		case 308: return "Permanent Redirect";

		// 4xx — Client Error
		case 400: return "Bad Request";
		case 401: return "Unauthorized";
		case 402: return "Payment Required";
		case 403: return "Forbidden";
		case 404: return "Not Found";
		case 405: return "Method Not Allowed";
		case 406: return "Not Acceptable";
		case 407: return "Proxy Authentication Required";
		case 408: return "Request Timeout";
		case 409: return "Conflict";
		case 410: return "Gone";
		case 411: return "Length Required";
		case 412: return "Precondition Failed";
		case 413: return "Content Too Large";
		case 414: return "URI Too Long";
		case 415: return "Unsupported Media Type";
		case 416: return "Range Not Satisfiable";
		case 417: return "Expectation Failed";
		case 418: return "I'm a Teapot";
		case 421: return "Misdirected Request";
		case 422: return "Unprocessable Content";
		case 423: return "Locked";
		case 424: return "Failed Dependency";
		case 425: return "Too Early";
		case 426: return "Upgrade Required";
		case 428: return "Precondition Required";
		case 429: return "Too Many Requests";
		case 431: return "Request Header Fields Too Large";
		case 451: return "Unavailable For Legal Reasons";

		// 5xx — Server Error
		case 500: return "Internal Server Error";
		case 501: return "Not Implemented";
		case 502: return "Bad Gateway";
		case 503: return "Service Unavailable";
		case 504: return "Gateway Timeout";
		case 505: return "HTTP Version Not Supported";
		case 506: return "Variant Also Negotiates";
		case 507: return "Insufficient Storage";
		case 508: return "Loop Detected";
		case 510: return "Not Extended";
		case 511: return "Network Authentication Required";

		default:  return "Unknown Status";
	}
}

/**
 * @brief Outputs the current date and time in the http header formatted form
 * @return Returns a string with date and time in GMT
 * @warning can throw
 */
std::string Responder::make_http_time()
{
	timespec	ts;
	struct tm	gmt;
	char		date_buf[64];
	static const char *days[] = {"Sun","Mon","Tue","Wed","Thu","Fri","Sat"};
	static const char *months[] = {"Jan","Feb","Mar","Apr","May","Jun","Jul","Aug","Sep","Oct","Nov","Dec"};

	if (clock_gettime(CLOCK_REALTIME, &ts) == -1)
	{
		throw std::runtime_error("Clock gettime error in make_http_time()");
	}
	gmtime_r(&ts.tv_sec, &gmt);
	snprintf(date_buf, sizeof(date_buf), "%s, %02d %s %04d %02d:%02d:%02d GMT", days[gmt.tm_wday], gmt.tm_mday, months[gmt.tm_mon], gmt.tm_year + 1900, gmt.tm_hour, gmt.tm_min, gmt.tm_sec);
	return (std::string(date_buf));
}

bool Responder::make_response()
{
	_http_time = make_http_time();
	return (false);
}

bool Responder::send_response(HttpParser& cli_parser)
{
	(void) cli_parser;
	make_response();
	std::cout << "lame ass shit" << _http_time << std::endl;
	return (false);
}



////////////////////juuuu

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



void Server::sendCgiResponse(){

    if(CgiHandler::isValidCgiOutput(_cgi.raw_output, _cgi.cgi_response, *this))
    {
        // std::cout << "[DEBUG CGI PARSING] Script Output parsed successfully." << std::endl;
        // std::cout << "\n===========CGI OUTPUT=================\n";
        // std::cout << "[DEBUG CGI PARSING] CGI Status Code: " << _cgi.cgi_response.cgi_statusCode << std::endl;
        // std::cout << "[DEBUG CGI PARSING] CGI Status Message: " << _cgi.cgi_response.cgi_statusMessage << std::endl;
        // std::cout << "[DEBUG CGI PARSING] CGI Headers:\n" << std::endl;
        // for (std::map<std::string, std::string>::const_iterator it = _cgi.cgi_response.cgi_headers.begin(); it != _cgi.cgi_response.cgi_headers.end(); ++it)
        // {
        //     std::cout << it->first << ": " << it->second << std::endl;
        // }
        // std::cout << "\nCGI Body: \n" << _cgi.cgi_response.cgi_body << std::endl;     
        // //send HTTP Response to client

        response.reset();

        // 2. Set status line details
        response.statusCode = intoToString(_cgi.cgi_response.cgi_statusCode);
        response.statusMessage = Response::getHttpStatusMessage(_cgi.cgi_response.cgi_statusCode);

        // 3. Build default error HTML body
        response.body.reserve(_cgi.cgi_response.cgi_body.size());
        response.body.append(_cgi.cgi_response.cgi_body);

        // 4. Forward CGI headers first (excluding internal CGI status)
        response.headers = _cgi.cgi_response.cgi_headers;

        if (response.headers.find("content-type") == response.headers.end()) {
            response.headers["content-type"] = "text/html";}

        // 5. Set required headers
        response.headers["content-length"] = intoToString(response.body.size());
        response.headers["connection"] = (this->getCgiProcess().cgi_response.cgi_keep_alive) ? "keep-alive" : "close";

        // 6. Serialize and transmit
        response.serialize(); //add status line and convert response to std::string to raw_response
        std::cout << "[DEBUG] Ready to send error response:\n" << response.raw_response << std::endl;
        send(this->_client_fd, response.raw_response.c_str(), response.raw_response.size(), 0);
    }
    else
    {
        std::cout << "[ERROR] CGI OUTPUT: " << _cgi.raw_output << std::endl;
        std::cout << "[ERROR]  Failed to parse CGI output." << std::endl;
        Cgi::cgiFail()
        sendErrorResponse(_cgi.cgi_response.cgi_statusCode); // 502 for gateway/process communication failures. The Server could not communicate with the CGI process (Gateway) properly. = 502 Bad Gateway
    }
}


