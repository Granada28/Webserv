#ifndef CONFIG_HPP
#define CONFIG_HPP

#include <string>
#include <vector>
#include <map>
#include <cstddef>
#include <iostream>
#include <cctype>



struct LocationBlock
{
    std::string path;
    std::string root;
    std::vector<std::string> allowed_methods;
    std::string index;
    bool autoindex;
    std::string cgiPath;
    std::string uploadPath;
    
    int redirect_code;    
    size_t client_max_body_size;

    LocationBlock()
    : autoindex(false)
    , redirect_code(0)
    , client_max_body_size(0)
    {}
};

struct ServerBlock
{
    int                         port;
    std::string                 host;
    std::vector<std::string>    server_names;     
    std::string                 root;
    std::map<int, std::string>  errorPages;
    size_t                      client_max_body_size;
    std::vector<LocationBlock>  locations;
    
    std::vector<std::string>    defaultMethods; //nginx behavior

        ServerBlock()
        : port(80)
        , host("0.0.0.0")
        , client_max_body_size(1048576) // 1 MB
    {}
};

class Config
{
public:
    class ConfigException : public std::exception
    {
    public:
        explicit ConfigException(const std::string& msg) : _msg(msg) {}
        virtual ~ConfigException() throw() {}
        virtual const char* what() const throw() { return _msg.c_str(); }

    private:
        std::string _msg;
    };
    Config(){};
    ~Config(){};

    // Parse the config file at `path`. Throws ConfigException on any error.
    void parse(const std::string& path);

    // Read-only access to all parsed server blocks.
    const std::vector<ServerBlock>& getServers() const;

    // ── Routing helpers (used by Server and HTTP layer) ───────────────────
    //
    // matchServer():
    //   1. Exact server_name + port match  ->  return that block
    //   2. Fallback: first block listening on `port`
    //   3. Returns NULL if no block listens on that port at all
    ServerBlock* find_server(int port,const std::string& hostname) const;
    //const ServerBlock*   matchServer(const std::string& host, int port) const;

    // findLocation():
    //   Longest-prefix match of `uri_path` against all location paths in `srv`.
    //   Returns NULL if no location matches.
    static const LocationBlock* findMatchingLocation(const ServerBlock& server, const std::string& reqPath);
    //const LocationBlock* findLocation(const ServerBlock& srv,
    //                                  const std::string& uri_path) const;

    //implemented (J)
    static const Config& setup_test(); //Inside config.cpp JUST for testing, hardcoding a configfile, not for real webserv
    void addServer(const ServerBlock& server) {_serverBlocks.push_back(server);}

    //not implented yet
    const ServerBlock* getDefaultServer(int port) const;

    // ── Internal token types (used only during parse()) ───────────────────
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

        Token(TokenType t, const std::string& v, int l)
            : type(t), value(v), line(l) {}
    };

    // ── Parsed data ───────────────────────────────────────────────────────
    std::vector<ServerBlock> _serverBlocks;
    // std::vector<ServerBlock> _servers;

    // ── Token stream state (used during parse()) ──────────────────────────
    std::vector<Token> _tokens;
    size_t             _pos;

    // ── Tokenizer ─────────────────────────────────────────────────────────
    void tokenize(const std::string& src);

    // ── Token access helpers ──────────────────────────────────────────────
    const Token&             peek() const;
    Token                    nextToken();
    Token                    consume(TokenType expected);
    std::vector<std::string> collectArgs(int& outLine);

    // ── Block parsers ─────────────────────────────────────────────────────
    std::vector<ServerBlock> runParser();
    ServerBlock              parseServer();
    LocationBlock            parseLocation(const std::string& path);
};


#endif
