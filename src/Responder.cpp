/* ************************************************************************** */
/*                                                                            */
/*                                                        :::      ::::::::   */
/*   Responder.cpp                                      :+:      :+:    :+:   */
/*                                                    +:+ +:+         +:+     */
/*   By: tanschpe <tanschpe@student.42wolfsburg.    +#+  +:+       +#+        */
/*                                                +#+#+#+#+#+   +#+           */
/*   Created: 2026/09/22 20:54:22 by tanschpe          #+#    #+#             */
/*   Updated: 2026/10/01 16:51:08 by tanschpe         ###   ########.fr       */
/*                                                                            */
/* ************************************************************************** */

#include "Responder.hpp"
#include "Client.hpp"

Responder::Responder(): _http_status(200), _http_time(""), _content_length(""), _body_buffer()
{
	// std::cout << "Responder default constructor called" << std::endl;
}


/**
 * @brief Outputs the string for the reason if you input the code
 */
inline std::string Responder::reasoner(int status)
{
	switch (status)
	{
		// 1xx — Informational
		case 100: return "Continue";//IMPORTANT
		case 101: return "Switching Protocols";
		case 102: return "Processing";
		case 103: return "Early Hints";

		// 2xx — Success
		case 200: return "OK";//IMPORTANT
		case 201: return "Created";//IMPORTANT
		case 202: return "Accepted";
		case 203: return "Non-Authoritative Information";
		case 204: return "No Content";//IMPORTANT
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
		case 400: return "Bad Request";//IMPORTANT
		case 401: return "Unauthorized";
		case 402: return "Payment Required";
		case 403: return "Forbidden";//IMPORTANT
		case 404: return "Not Found";//IMPORTANT
		case 405: return "Method Not Allowed";//IMPORTANT
		case 406: return "Not Acceptable";
		case 407: return "Proxy Authentication Required";
		case 408: return "Request Timeout";
		case 409: return "Conflict";
		case 410: return "Gone";
		case 411: return "Length Required";
		case 412: return "Precondition Failed";
		case 413: return "Content Too Large";//IMPORTANT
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
		case 500: return "Internal Server Error";//IMPORTANT
		case 501: return "Not Implemented";
		case 502: return "Bad Gateway";
		case 503: return "Service Unavailable";
		case 504: return "Gateway Timeout";
		case 505: return "HTTP Version Not Supported";//IMPORTANT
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
inline std::string Responder::make_http_time()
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

// bool Responder::buffer_request_file(std::string path)
// {
// 	std::string directroy;
// }

inline bool Responder::make_response()
{
	_http_time = make_http_time();
	return (false);
}

bool Responder::send_response(HttpRequest& req)
{
	(void) req;
	std::cout << "URI PATH IS:" << req.uri.path << "<END" << std::endl;
	make_response();
	// std::cout << "lame ass shit" << _http_time << std::endl;
	return (false);
}