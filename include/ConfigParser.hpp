#ifndef CONFIGPARSER_HPP
#define CONFIGPARSER_HPP

#include <exception>
#include <map>
#include <stdexcept>
#include <string>
#include <vector>

#define MAX_BODY_SIZE 1048576

enum Directive
{
    DIR_LISTEN,
    DIR_SERVER_NAME,
    DIR_ROOT,
    DIR_CLIENT_MAX_BODY_SIZE,
    DIR_ERROR_PAGE,
    DIR_LOCATION,
    DIR_ALLOWED_METHODS,
    DIR_INDEX,
    DIR_AUTOINDEX,
    DIR_UPLOAD_STORE,
    DIR_CGI_PASS,
    DIR_CGI_EXT,
    DIR_RETURN,
    DIR_UNKNOWN
};

// ─────────────────────────────────────────────────────────────────────────────
// LocationBlock — represents a single `location { }` block
//
// Directive reference (42 subject):
//   allowed_methods  GET POST DELETE;
//   root             /var/www/html;
//   index            index.html;
//   autoindex        on | off;
//   upload_store     /var/www/uploads;
//   cgi_pass         /usr/bin/python3;
//   cgi_ext          .py;
//   return           301 /new-path;
//   client_max_body_size  10M;
// ─────────────────────────────────────────────────────────────────────────────
struct LocationBlock
{
    std::string              path;
    std::string              root;
    std::vector<std::string> allowed_methods;
    std::string              index;
    bool                     autoindex;
    std::string              upload_store;
    std::string              cgi_pass;
    std::string              cgi_ext;
    std::string              redirect_url;
    int                      redirect_code;
    size_t                   client_max_body_size;
    bool                     has_max_body_size;

    LocationBlock() : has_max_body_size(false) {}
};

// ─────────────────────────────────────────────────────────────────────────────
// ServerBlock — represents a single `server { }` block (one virtual host)
//
// Directive reference (42 subject):
//   listen           127.0.0.1:8080;   OR just   8080;
//   server_name      localhost example.com;
//   root             /var/www/html;
//   error_page       404 /errors/404.html;
//   client_max_body_size  10M;
// ─────────────────────────────────────────────────────────────────────────────
struct ServerBlock
{
    int                        port;
    std::string                host;
    std::vector<std::string>   server_names;
    std::string                root;
    std::map<int, std::string> error_pages;
    size_t                     client_max_body_size;
    std::vector<LocationBlock> locations;
    std::vector<std::string>   defaultMethods;
};

// ─────────────────────────────────────────────────────────────────────────────
// ConfigParser — parses an NGINX-like config file into ServerBlock objects
//
// Usage:
//   ConfigParser cfg;
//   cfg.parse(argv[1]);
//   const ServerBlock* srv = cfg.matchServer("localhost", 8080);
//   const LocationBlock* loc = cfg.findLocation(*srv, "/cgi-bin/calc.py");
// ─────────────────────────────────────────────────────────────────────────────
class ConfigParser
{
public:
    // Thrown by parse() on any syntax or semantic error.
    class ConfigException : public std::exception
    {
    public:
        explicit ConfigException(const std::string& msg) : _msg(msg) {}
        ConfigException(const ConfigException& other) : std::exception(other), _msg(other._msg) {}
        ConfigException& operator=(const ConfigException& other)
        {
            if (this != &other)
                _msg = other._msg;
            return *this;
        }
        virtual ~ConfigException() throw() {}
        virtual const char* what() const throw() { return _msg.c_str(); }

    private:
        ConfigException();

        std::string _msg;
    };

    ConfigParser();
    ~ConfigParser();

    // Parse the config file at path. Throws ConfigException on any error.
    void parse(const std::string& path);
    // Read-only access to all parsed server blocks.
    const std::vector<ServerBlock>& getServers() const;
    // matchServer():
    //   1. Exact server_name + port match -> return that block
    //   2. Fallback: first block listening on port
    //   3. Returns NULL if no block listens on that port at all
    const ServerBlock* matchServer(const std::string& host, int port) const;
    // findLocation():
    //   Longest-prefix match of uri_path against all location paths in srv.
    //   Returns NULL if no location matches.
    static const LocationBlock* findLocation(const ServerBlock& srv, const std::string& uri_path);

private:
    // Non-copyable (declared, not defined)
    ConfigParser(const ConfigParser& other);
    ConfigParser& operator=(const ConfigParser& other);

    enum TokenType
    {
        TOK_WORD,
        TOK_OPEN_BRACE,
        TOK_CLOSE_BRACE,
        TOK_SEMICOLON,
        TOK_EOF
    };

    struct Token
    {
        TokenType   type;
        std::string value;
        int         line;

        Token(TokenType t, const std::string& v, int l) : type(t), value(v), line(l) {}
    };

    std::vector<ServerBlock> _servers;
    std::vector<Token>       _tokens;
    size_t                   _pos;

    void                     tokenize(const std::string& src);
    const Token&             peek() const;
    Token                    nextToken();
    Token                    consume(TokenType expected);
    std::vector<std::string> collectArgs(int& outLine);
    std::vector<ServerBlock> runParser();
    ServerBlock              parseServer();
    LocationBlock            parseLocation(const std::string& path);
};

#endif
