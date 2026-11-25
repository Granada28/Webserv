#include "Cgi.hpp"
#include "Client.hpp"

// Converts a string to lowercase (for case-insensitive header keys)
static std::string to_lower(std::string s)
{
    for (std::string::size_type i = 0; i < s.size(); ++i)
    {
        if (s[i] >= 'A' && s[i] <= 'Z')
            s[i] = static_cast<char>(s[i] + ('a' - 'A'));
    }
    return s;
}

// Removes leading and trailing whitespace characters
static std::string trim(const std::string& s)
{
    size_t start = s.find_first_not_of(" \t\r\n");
    if (start == std::string::npos)
        return "";
    size_t end = s.find_last_not_of(" \t\r\n");
    return s.substr(start, end - start + 1);
}

// Called from parseHeaders() if the CGI response provided a Status: header.
// Per RFC 3875 (Section 6.2.1), the Status: header from a CGI script is
// optional, not mandatory. Checks if status is valid and saves it in struct
// CgiResponse.
bool CgiHandler::isValidStatus(CgiResponse& cgi_response, const std::string& value)
{
    if (value.size() < 3 || !std::isdigit(static_cast<unsigned char>(value[0])) ||
        !std::isdigit(static_cast<unsigned char>(value[1])) ||
        !std::isdigit(static_cast<unsigned char>(value[2])))
    {
        return false;
    }

    if (value.size() > 3 && value[3] != ' ' && value[3] != '\t')
        return false;

    cgi_response.cgi_statusCode = std::atoi(value.substr(0, 3).c_str());

    if (cgi_response.cgi_statusCode < 100 || cgi_response.cgi_statusCode > 599)
        return false;

    size_t msgStart = value.find_first_not_of(" \t", 3);
    if (msgStart == std::string::npos)
        cgi_response.cgi_statusMessage = "";
    else
        cgi_response.cgi_statusMessage = value.substr(msgStart);
    return true;
}

// Called from parseHeaders().
// Empty keys are invalid (e.g. ": 123"); values may be empty (e.g.
// "content-length: ").
bool CgiHandler::isValidKey(const std::string& key)
{
    if (key.empty())
        return false;

    if (key[key.size() - 1] == ' ' || key[key.size() - 1] == '\t')
        return false;

    for (size_t i = 0; i < key.size(); ++i)
    {
        char c = key[i];
        bool valid = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') ||
                     c == '!' || c == '#' || c == '$' || c == '%' || c == '&' || c == '\'' ||
                     c == '*' || c == '+' || c == '-' || c == '.' || c == '^' || c == '_' ||
                     c == '`' || c == '|' || c == '~';

        if (!valid)
            return false;
    }
    return true;
}

bool CgiHandler::isValidLocation(const std::string& location)
{
    if (location.empty())
        return false;

    if (location.find_first_of(" \t\r\n") != std::string::npos)
        return false;

    if (location[0] == '/')
        return true;

    size_t scheme_pos = location.find("://");
    if (scheme_pos != std::string::npos && scheme_pos > 0)
        return true;

    return false;
}

// Content-Type header must have MIME type in format type/subtype, optionally
// followed by "; parameter=value". Expects ct to be passed without leading or
// trailing whitespace.
bool CgiHandler::isValidContentType(const std::string& ct)
{
    if (ct.empty())
        return false;

    std::string media_type;
    size_t      semicolon = ct.find(';');
    if (semicolon == std::string::npos)
        media_type = ct;
    else
        media_type = ct.substr(0, semicolon);

    if (media_type.empty())
        return false;

    size_t end = media_type.find_last_not_of(" \t");
    if (end == std::string::npos)
        return false;
    media_type = media_type.substr(0, end + 1);

    if (media_type.find_first_of(" \t") != std::string::npos)
        return false;

    size_t slash = media_type.find('/');
    if (slash == std::string::npos || slash == 0 || slash == media_type.size() - 1)
        return false;

    if (media_type.find('/', slash + 1) != std::string::npos)
        return false;

    return true;
}

void CgiHandler::parseKeepAlive(bool& keep_alive, const std::map<std::string, std::string>& headers)
{
    std::map<std::string, std::string>::const_iterator it = headers.find("connection");
    if (it != headers.end())
    {
        if (it->second == "keep-alive")
            keep_alive = true;
        else if (it->second == "close")
            keep_alive = false;
    }
    else
    {
        keep_alive = true;
    }
}

/*
 * Called from parseCgiOutput().
 * Parses CGI header lines (must contain ':', no leading whitespace/obs-fold,
 * valid token keys). RFC 3875 requires Content-Type or Location; Status is
 * optional and defaults to 200 OK (or 302 Found on Location). Strips trailing
 * '\r' when scripts emit '\r\n' before '\n'.
 */
bool CgiHandler::parseHeaders(CgiResponse& cgi_response, const std::string& headerBlock)
{
    std::istringstream stream(headerBlock);
    std::string        line;
    // std::cout << "[DEBUG] block=[" << headerBlock << "] size=" <<
    // headerBlock.size() << std::endl;

    while (std::getline(stream, line))
    {
        if (!line.empty() && line[line.size() - 1] == '\r')
            line.erase(line.size() - 1);
        if (line.empty())
            break;

        if (line[0] == ' ' || line[0] == '\t')
        {
            std::cerr << "[ERROR] CGI emitted invalid header with leading whitespace "
                         "(obs-fold)\n";
            return false;
        }

        size_t colon = line.find(':');
        if (colon == std::string::npos || colon == 0)
        {
            std::cout << "[ERROR CGI Parsing] Malformed Header Line: " << line << std::endl;
            return false;
        }

        std::string key = to_lower(line.substr(0, colon));
        if (!CgiHandler::isValidKey(key))
        {
            std::cout << "[ERROR CGI Parsing] Invalid Header Key: " << key << std::endl;
            return false;
        }

        std::string val = trim(line.substr(colon + 1));

        if (key == "status")
        {
            if (!CgiHandler::isValidStatus(cgi_response, val))
            {
                std::cout << "[ERROR CGI Parsing] Invalid Status Header value: " << val
                          << std::endl;
                return false;
            }
            continue;
        }
        if (key == "set-cookie")
        {
            cgi_response.cgi_set_cookies.push_back(val);
            continue;
        }
        cgi_response.cgi_headers[key] = val;
    }

    // std::cout << "[DEBUG] map size=" << cgi_response.cgi_headers.size() <<
    // std::endl;
    CgiHandler::parseKeepAlive(cgi_response.cgi_keep_alive, cgi_response.cgi_headers);

    bool hasContentType =
        cgi_response.cgi_headers.find("content-type") != cgi_response.cgi_headers.end();
    bool hasLocation = cgi_response.cgi_headers.find("location") != cgi_response.cgi_headers.end();

    if (!hasContentType && !hasLocation)
    {
        std::cout << "[ERROR CGI Parsing] Neither Content-Type nor Location Header "
                     "was provided"
                  << std::endl;
        return false;
    }

    if (hasContentType && !CgiHandler::isValidContentType(cgi_response.cgi_headers["content-type"]))
    {
        std::cout << "[ERROR CGI Parsing] Content-Type Header was provided but is invalid"
                  << std::endl;
        return false;
    }

    if (hasLocation && !CgiHandler::isValidLocation(cgi_response.cgi_headers["location"]))
    {
        // std::cout << "[DEBUG CGI Parsing] Location Header was provided but is
        // invalid" << std::endl;
        return false;
    }

    if (cgi_response.cgi_statusCode == 0)
    {
        if (hasLocation)
        {
            cgi_response.cgi_statusCode = 302;
            cgi_response.cgi_statusMessage = "Found";
        }
        else
        {
            cgi_response.cgi_statusCode = 200;
            cgi_response.cgi_statusMessage = "OK";
        }
    }
    return true;
}

bool CgiHandler::splitHeadersBody(const std::string& raw_output, CgiResponse& cgi_response)
{
    size_t header_end = raw_output.find("\r\n\r\n");
    size_t delim_len = 4;
    if (header_end == std::string::npos)
    {
        header_end = raw_output.find("\n\n");
        delim_len = 2;
    }

    if (header_end == std::string::npos)
        return false;

    // std::cout << "[DEBUG CGI Parsing] CGI Output Header Block found. Header
    // length: " << header_end << " bytes." << std::endl;
    cgi_response.cgi_headers_raw = raw_output.substr(0, header_end);

    size_t body_offset = header_end + delim_len;
    if (body_offset <= raw_output.size())
    {
        cgi_response.body_offset = body_offset;
    }
    else
    {
        cgi_response.body_offset = raw_output.size();
    }

    return true;
}

// Called from Client::cgiCreateResponse()
bool CgiHandler::parseCgiOutput(CgiResponse& cgi_response, const std::string& raw_output)
{
    if (raw_output.empty())
    {
        // std::cout << "[DEBUG CGI Parsing] Raw Output EMPTY" << std::endl;
        return false;
    }

    if (!CgiHandler::splitHeadersBody(raw_output, cgi_response))
        return false;

    if (!CgiHandler::parseHeaders(cgi_response, cgi_response.cgi_headers_raw))
        return false;

    // std::cout << "[DEBUG CGI Parsing] headers OK" << std::endl;
    return true;
}
