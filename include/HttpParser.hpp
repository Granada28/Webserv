#ifndef HTTP_PARSER_HPP
#define HTTP_PARSER_HPP

#include <iostream>
#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <map>
#include <sstream>
#include <string>
#include <vector>

#define MAX_EVENTS 64
#define BACKLOG 10
#define RECV_BUF 4096
#define TIMEOUT_MS 30000
#define MAX_HEADER_SIZE 8192

enum ParseError
{
    ERR_NONE = 0,
    ERR_BAD_REQUEST = 400,
    ERR_TOO_LARGE = 413,
    ERR_NOT_IMPLEMENTED = 501
};

enum ParseState
{
    PS_REQUEST_LINE,
    PS_HEADERS,
    PS_HEADERS_COMPLETE,
    PS_BODY_CONTENT_LENGTH,
    PS_BODY_CHUNKED,
    PS_COMPLETE,
    PS_ERROR
};

enum ResourceType
{
    RES_STATIC_FILE,
    RES_CGI_SCRIPT,
    RES_DIRECTORY,
    RES_UPLOAD,
    RES_DELETE,
    RES_POST_PLAIN,
    RES_ERROR
};

struct HttpRequest
{
    HttpRequest();    // Definition now inside httpParser.cpp
    
    void clear();     // Definition now inside httpParser.cpp
    
    std::string method;
    std::string path;
    std::string query;
    std::string version;

    std::map<std::string, std::string> headers;
    std::map<std::string, std::string> cookies;
    std::string body;
    size_t      content_length;
    std::string content_type;

    std::string getCookie(const std::string& name) const;

};

class HttpParser{

public:
    HttpParser();
    HttpParser(const HttpParser& src);
    HttpParser& operator=(const HttpParser& src);
    ~HttpParser();

    void                feed(const char* data, size_t len);
    void                process(int fd);
    void                reset();

    bool                chunked_or_length();
    static void         parseKeepAlive(bool& keep_alive, const std::map<std::string, std::string>& headers);
    std::string         validHostname();
    
    int                 errorCodeParser() const;
    void                setMaxBodySize(size_t size);
    const std::string&  InputBuffer() const;
    const ParseState&   parseState() const;
    //HttpRequest&        request();
    
    HttpRequest         request;
    
    void                print_result();//testing
    
    private:
    ParseState          _state;
    ParseError          _error;
    std::string         _input_buffer;
    size_t              _bytes_remaining;
    bool                _chunked_zero_seen;
    size_t              _chunk_bytes_remaining;
    size_t              _maxBodySize;

    bool                set_error(ParseError err);

    //requestline
    bool                parse_request_line();
    bool                parse_uri(std::string& raw_uri);
    static bool         percent_decode(const std::string &src, std::string &dest);
    static bool         normalize_path(const std::string& src, std::string& dest);

    //parse headers
    bool                parse_headers();
    void                parse_cookies();
    bool                headers_arrived();
    bool                check_host();
    static bool         is_valid_key(const std::string& key);
    static int          hex_val(char c);

    //body
    bool                parse_body_content_length();
    bool                parse_body_chunked(int fd);
};

#endif
