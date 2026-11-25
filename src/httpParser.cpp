#include "HttpParser.hpp"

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

void HttpParser::process(int fd)
{
    while (true)
    {
        switch (_state)
        {
            case PS_REQUEST_LINE:
            {
                if (!parse_request_line())
                    return;
                break;
            }
            case PS_HEADERS:
            {
                if (!parse_headers())
                    return;
                break;
            }
            case PS_HEADERS_COMPLETE:
            {
                return;
            }
            case PS_BODY_CONTENT_LENGTH:
            {
                if (!parse_body_content_length())
                    return;
                break;
            }
            case PS_BODY_CHUNKED:
            {
                if (!parse_body_chunked(fd))
                    return;
                break;
            }
            case PS_COMPLETE:
            case PS_ERROR:
            {
                return;
            }
        }
    }
}

void HttpParser::feed(const char* buf, size_t bytesread)
{
    _input_buffer.append(buf, bytesread);
}

/*
 * Reads the first line: "METHOD URI HTTP/VERSION\r\n"
 * Validates method and HTTP version.
 * Splits the URI into path + query string.
 */
bool HttpParser::parse_request_line()
{
    size_t crlf = _input_buffer.find("\r\n");
    if (crlf == std::string::npos)
    {
        if (_input_buffer.size() > MAX_HEADER_SIZE)
            return set_error(ERR_BAD_REQUEST);
        return false;
    }

    std::string line = _input_buffer.substr(0, crlf);
    _input_buffer.erase(0, crlf + 2);

    while (line.empty())
    {
        // std::cout << "[DEBUG HTTP PARSER] Empty Requestline, ignoring" <<
        // std::endl;
        return true;
    }
    // std::cout << "[DEBUG HTTP PARSER] Request Line: " << line << std::endl;

    std::istringstream ss(line);
    std::string        method, raw_uri, version, trailing;
    if (!(ss >> method >> raw_uri >> version) || (ss >> trailing))
        return set_error(ERR_BAD_REQUEST);

    if (method != "GET" && method != "POST" && method != "DELETE" && method != "PUT" &&
        method != "HEAD" && method != "OPTIONS" && method != "PATCH")
        return set_error(ERR_NOT_IMPLEMENTED);

    if (version != "HTTP/1.1" && version != "HTTP/1.0")
        return set_error(ERR_NOT_IMPLEMENTED);

    if (raw_uri[0] != '/')
        return set_error(ERR_BAD_REQUEST);

    if (!parse_uri(raw_uri))
        return false;

    request.method = method;
    request.version = version;

    _state = PS_HEADERS;
    return true;
}

bool HttpParser::parse_uri(std::string& raw_uri)
{
    std::string raw_path;

    size_t qmark = raw_uri.find('?');
    if (qmark == std::string::npos)
    {
        raw_path = raw_uri;
    }
    else
    {
        raw_path = raw_uri.substr(0, qmark);
        request.query = raw_uri.substr(qmark + 1);
    }

    std::string decoded_path;
    if (!percent_decode(raw_path, decoded_path))
        return set_error(ERR_BAD_REQUEST);
    // std::cout << "[DEBUG] Decoded path: " << decoded_path << std::endl;
    if (!normalize_path(decoded_path, request.path))
        return set_error(ERR_BAD_REQUEST);
    // std::cout << "[DEBUG HTTP PARSER] Normalized path: " << request.path <<
    // std::endl;
    return true;
}

// - Rejects any URI that is empty or does not begin with a leading '/'
// - Collapses consecutive slashes into a single slash (e.g., "//a///b//" ->
// "/a/b/")
// - Removes self-referential '.' segments while preserving directory context
// (e.g., "/a/./b" -> "/a/b", "/a/." -> "/a/")
// - Pops the previous directory segment when encountering a valid ".." (e.g.,
// "/a/b/../c" -> "/a/c"); false above root
// - Preserves trailing slash if the original URI ended with '/', '/.' or '/..'
// (e.g., "/a/b/.." -> "/a/")
// - Reduces an empty or fully-popped path to root ("/")
bool HttpParser::normalize_path(const std::string& src, std::string& dest)
{
    if (src.empty() || src[0] != '/')
        return false;

    std::string out;
    std::string last;
    out.reserve(src.size());

    size_t pos = 0;

    while (pos < src.size())
    {
        size_t end = src.find('/', pos);
        if (end == std::string::npos)
            end = src.size();

        std::string seg = src.substr(pos, end - pos);
        pos = end + 1;

        if (seg.empty())
            continue;

        last = seg;
        if (seg == "..")
        {
            if (out.empty())
                return false;
            out.erase(out.rfind('/'));
        }
        else if (seg != ".")
        {
            out.append("/");
            out.append(seg);
        }
    }

    bool is_dir = (src[src.size() - 1] == '/') || last == "." || last == "..";

    if (out.empty())
    {
        dest = "/";
    }
    else
    {
        if (is_dir)
            out.append("/");
        dest = out;
    }
    return true;
}

bool HttpParser::percent_decode(const std::string& src, std::string& dest)
{
    std::string result;
    result.reserve(src.size());

    for (size_t i = 0; i < src.size(); ++i)
    {
        if (src[i] == '%')
        {
            if (i + 2 >= src.size())
                return false;

            int hi = hex_val(src[i + 1]);
            int lo = hex_val(src[i + 2]);

            if (hi < 0 || lo < 0)
                return false;

            char byte = static_cast<char>((hi << 4) | lo);

            if (byte == '\0')
                return false;

            result += byte;
            i += 2;
        }
        else
        {
            result += src[i];
        }
    }
    dest = result;
    return true;
}

/*
 * Reads header lines until "\r\n\r\n" is reached.
 * Format: "key: Value\r\n" (key normalized to lowercase, value trimmed).
 * Rejects obsolete header folding (lines beginning with space or tab).
 * Multiple Cookie headers are joined with "; "; duplicate
 * Content-Length/Transfer-Encoding are rejected.
 */
bool HttpParser::parse_headers()
{
    if (!headers_arrived())
        return false;

    while (true)
    {
        size_t crlf = _input_buffer.find("\r\n");
        if (crlf == std::string::npos)
            return set_error(ERR_BAD_REQUEST);

        std::string line = _input_buffer.substr(0, crlf);

        if (line.empty())
        {
            _input_buffer.erase(0, crlf + 2);
            parse_cookies();
            _state = PS_HEADERS_COMPLETE;
            return true;
        }

        _input_buffer.erase(0, crlf + 2);

        size_t colon = line.find(':');
        if (colon == std::string::npos || colon == 0)
            return set_error(ERR_BAD_REQUEST);

        if (line[colon - 1] == ' ' || line[colon - 1] == '\t')
            return set_error(ERR_BAD_REQUEST);

        if (line[0] == ' ' || line[0] == '\t')
            return set_error(ERR_BAD_REQUEST);

        std::string key = to_lower(line.substr(0, colon));
        if (!is_valid_key(key))
            return set_error(ERR_BAD_REQUEST);

        std::string value = trim(line.substr(colon + 1));

        if (key == "content-length" && request.headers.find(key) != request.headers.end())
            return set_error(ERR_BAD_REQUEST);

        if (key == "transfer-encoding" && request.headers.find(key) != request.headers.end())
            return set_error(ERR_BAD_REQUEST);

        if (key == "cookie" && request.headers.find(key) != request.headers.end())
            request.headers[key] += "; " + value;
        else
            request.headers[key] = value;
    }
}

void HttpParser::parse_cookies()
{
    std::map<std::string, std::string>::const_iterator it = request.headers.find("cookie");
    if (it == request.headers.end() || it->second.empty())
        return;

    const std::string& raw = it->second;
    size_t             pos = 0;
    while (pos < raw.size())
    {
        size_t semi = raw.find(';', pos);
        if (semi == std::string::npos)
            semi = raw.size();
        std::string pair = trim(raw.substr(pos, semi - pos));
        size_t      eq = pair.find('=');
        if (eq != std::string::npos && eq > 0)
        {
            std::string name = trim(pair.substr(0, eq));
            std::string val = trim(pair.substr(eq + 1));
            if (!name.empty())
                request.cookies[name] = val;
        }
        pos = semi + 1;
    }
}

// Wait for complete headers to arrive and prevent oversized headers
bool HttpParser::headers_arrived()
{
    size_t header_end = _input_buffer.find("\r\n\r\n");

    if (header_end == std::string::npos)
    {
        if (_input_buffer.size() > MAX_HEADER_SIZE)
            return set_error(ERR_BAD_REQUEST);
        return false;
    }
    else if (header_end + 4 > MAX_HEADER_SIZE)
    {
        return set_error(ERR_BAD_REQUEST);
    }
    return true;
}

std::string HttpParser::validHostname()
{
    std::map<std::string, std::string>::const_iterator it = request.headers.find("host");

    if (it == request.headers.end())
        return "";

    if (it->second.empty())
        return "";

    const std::string& host = it->second;
    size_t             colon = host.find(':');

    if (colon == std::string::npos)
        return host;

    return host.substr(0, colon);
}

int HttpParser::hex_val(char c)
{
    if (c >= '0' && c <= '9')
        return c - '0';
    if (c >= 'a' && c <= 'f')
        return c - 'a' + 10;
    if (c >= 'A' && c <= 'F')
        return c - 'A' + 10;
    return -1;
}

bool HttpParser::is_valid_key(const std::string& name)
{
    if (name.empty())
        return false;

    for (size_t i = 0; i < name.size(); ++i)
    {
        char c = name[i];
        bool valid = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') ||
                     c == '!' || c == '#' || c == '$' || c == '%' || c == '&' || c == '\'' ||
                     c == '*' || c == '+' || c == '-' || c == '.' || c == '^' || c == '_' ||
                     c == '`' || c == '|' || c == '~';

        if (!valid)
            return false;
    }

    return true;
}

// Prefer Transfer-Encoding over Content-Length if both are present, but parse
// both. If neither is present, treat as no body.
bool HttpParser::chunked_or_length()
{
    std::map<std::string, std::string>::iterator te = request.headers.find("transfer-encoding");
    std::map<std::string, std::string>::iterator cl = request.headers.find("content-length");

    if (te == request.headers.end() && cl == request.headers.end())
    {
        // std::cout << "[DEBUG HTTP PARSER] No Body given. Parsing Complete" <<
        // std::endl;
        _state = PS_COMPLETE;
        return true;
    }

    if (cl != request.headers.end())
    {
        const std::string& value = cl->second;

        if (value.empty())
        {
            // std::cout << "[DEBUG  HTTP PARSER] Content-Length is empty" <<
            // std::endl;
            return set_error(ERR_BAD_REQUEST);
        }

        size_t len = 0;

        for (size_t i = 0; i < value.size(); ++i)
        {
            if (value[i] < '0' || value[i] > '9')
            {
                // std::cout << "[DEBUG  HTTP PARSER] Content-Length contains
                // non-numeric characters" << std::endl;
                return set_error(ERR_BAD_REQUEST);
            }

            size_t digit = value[i] - '0';
            if (len > _maxBodySize / 10 || (len == _maxBodySize / 10 && digit > _maxBodySize % 10))
            {
                // std::cout << "[DEBUG  HTTP PARSER] Content-Length is too large. Max
                // allowed: " << _maxBodySize << std::endl;
                return set_error(ERR_TOO_LARGE);
            }
            len = len * 10 + digit;
        }

        request.content_length = len;
        if (len == 0)
        {
            // std::cout << "[DEBUG HTTP PARSER] Body of size 0. Parsing Complete " <<
            // std::endl;
            _state = PS_COMPLETE;
        }
        else
        {
            // std::cout << "[DEBUG HTTP PARSER] Body with Content Length: " << len <<
            // std::endl;
            _state = PS_BODY_CONTENT_LENGTH;
        }
    }

    if (te != request.headers.end())
    {
        if (te->second.empty())
            return set_error(ERR_BAD_REQUEST);

        std::string encoding = to_lower(trim(te->second));
        if (encoding != "chunked")
            return set_error(ERR_BAD_REQUEST);
        // std::cout << "[DEBUG HTTP PARSER] Transfer Encoding Chunked" <<
        // std::endl;
        _state = PS_BODY_CHUNKED;
    }
    return true;
}

// Parse body when Content-Length is given
bool HttpParser::parse_body_content_length()
{
    if (request.content_length > _maxBodySize)
        return set_error(ERR_TOO_LARGE);

    if (request.body.empty() && request.content_length > 0)
        request.body.reserve(request.content_length);

    size_t needed = request.content_length - request.body.size();
    size_t to_take = std::min(_input_buffer.size(), needed);
    request.body.append(_input_buffer, 0, to_take);
    _input_buffer.erase(0, to_take);

    if (request.body.size() == request.content_length)
    {
        if (request.method == "GET")
            request.body.clear();
        _state = PS_COMPLETE;
        return true;
    }

    return false;
}

// Parse Transfer-Encoding: chunked body (e.g.
// "5;ext=foo\r\nHello\r\n0;last=true\r\n\r\n")
bool HttpParser::parse_body_chunked(int fd)
{
    size_t offset = 0;
    (void)fd;

    while (true)
    {
        if (_chunked_zero_seen)
        {
            if (_input_buffer.size() - offset < 2)
            {
                _input_buffer.erase(0, offset);
                return false;
            }
            if (_input_buffer.compare(offset, 2, "\r\n") != 0)
            {
                _input_buffer.erase(0, offset);
                return set_error(ERR_BAD_REQUEST);
            }
            _input_buffer.erase(0, offset + 2);
            _state = PS_COMPLETE;
            // std::cout << "[DEBUG HTTP PARSER] Completed parsing the chunked Body on
            // fd: " << fd
            // << " total_body=" << request.body.size() << std::endl;
            return true;
        }

        if (_bytes_remaining == 0)
        {
            size_t pos = _input_buffer.find("\r\n", offset);
            if (pos == std::string::npos)
            {
                _input_buffer.erase(0, offset);
                return false;
            }

            std::string chunkSize = _input_buffer.substr(offset, pos - offset);

            size_t ext_pos = chunkSize.find(';');
            if (ext_pos != std::string::npos)
                chunkSize = chunkSize.substr(0, ext_pos);

            size_t end = chunkSize.find_last_not_of(" \t");
            if (end == std::string::npos)
            {
                _input_buffer.erase(0, offset);
                return set_error(ERR_BAD_REQUEST);
            }
            chunkSize = chunkSize.substr(0, end + 1);

            size_t chunk_len = 0;
            for (size_t i = 0; i < chunkSize.size(); ++i)
            {
                int digit = hex_val(chunkSize[i]);
                if (digit < 0)
                {
                    _input_buffer.erase(0, offset);
                    return set_error(ERR_BAD_REQUEST);
                }
                size_t udigit = static_cast<size_t>(digit);
                if (chunk_len > (static_cast<size_t>(-1) - udigit) / 16)
                {
                    _input_buffer.erase(0, offset);
                    return set_error(ERR_TOO_LARGE);
                }
                chunk_len = chunk_len * 16 + udigit;
            }
            _bytes_remaining = chunk_len;

            offset = pos + 2;

            if (_bytes_remaining == 0)
            {
                _chunked_zero_seen = true;
                continue;
            }

            if (_bytes_remaining > _maxBodySize ||
                request.body.size() + _bytes_remaining > _maxBodySize)
            {
                _input_buffer.erase(0, offset);
                return set_error(ERR_TOO_LARGE);
            }
        }

        if (_input_buffer.size() - offset < _bytes_remaining + 2)
        {
            _input_buffer.erase(0, offset);
            return false;
        }

        if (_input_buffer.compare(offset + _bytes_remaining, 2, "\r\n") != 0)
        {
            _input_buffer.erase(0, offset);
            return set_error(ERR_BAD_REQUEST);
        }

        request.body.append(_input_buffer, offset, _bytes_remaining);
        offset += _bytes_remaining + 2;
        _bytes_remaining = 0;
    }
}

// Parse Connection header to determine keep-alive policy
// HTTP/1.1 defaults to keep-alive, HTTP/1.0 defaults to close.
void HttpParser::parseKeepAlive(bool& keep_alive, const std::map<std::string, std::string>& headers,
                                const std::string& version)
{
    keep_alive = (version != "HTTP/1.0");
    std::map<std::string, std::string>::const_iterator it = headers.find("connection");
    if (it != headers.end())
    {
        std::string value = to_lower(trim(it->second));
        if (value == "keep-alive")
            keep_alive = true;
        else if (value == "close")
            keep_alive = false;
    }
}

void HttpParser::setMaxBodySize(size_t size)
{
    _maxBodySize = size;
}

const std::string& HttpParser::InputBuffer() const
{
    return _input_buffer;
}

bool HttpParser::set_error(ParseError err)
{
    _error = err;
    _state = PS_ERROR;
    return false;
}

int HttpParser::errorCodeParser() const
{
    return static_cast<int>(_error);
}

const ParseState& HttpParser::parseState() const
{
    return _state;
}

void HttpParser::reset()
{
    _state = PS_REQUEST_LINE;
    _error = ERR_NONE;
    _chunked_zero_seen = false;
    _maxBodySize = 0;
    _bytes_remaining = 0;
    request.clear();
}

void HttpRequest::clear()
{
    method.clear();
    path.clear();
    query.clear();
    version.clear();
    headers.clear();
    cookies.clear();
    if (body.capacity() > 65536)
        std::string().swap(body);
    else
        body.clear();
    content_type.clear();
    content_length = 0;
}

std::string HttpRequest::getCookie(const std::string& name) const
{
    std::map<std::string, std::string>::const_iterator it = cookies.find(name);
    if (it != cookies.end())
        return it->second;
    return "";
}

HttpRequest::HttpRequest()
{
    clear();
}

HttpParser::HttpParser()
    : _state(PS_REQUEST_LINE),
      _error(ERR_NONE),
      _bytes_remaining(0),
      _chunked_zero_seen(false),
      _maxBodySize(0)
{
}

HttpParser::~HttpParser() {}

HttpParser::HttpParser(const HttpParser& src)
    : request(src.request),
      _state(src._state),
      _error(src._error),
      _input_buffer(src._input_buffer),
      _bytes_remaining(src._bytes_remaining),
      _chunked_zero_seen(src._chunked_zero_seen),
      _maxBodySize(src._maxBodySize)
{
}

HttpParser& HttpParser::operator=(const HttpParser& src)
{
    if (this != &src)
    {
        _state = src._state;
        _error = src._error;
        request = src.request;
        _input_buffer = src._input_buffer;
        _bytes_remaining = src._bytes_remaining;
        _chunked_zero_seen = src._chunked_zero_seen;
        _maxBodySize = src._maxBodySize;
    }
    return *this;
}
