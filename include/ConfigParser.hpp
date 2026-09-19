/* ************************************************************************** */
/*                                                                            */
/*                                                        :::      ::::::::   */
/*   ConfigParser.hpp                                   :+:      :+:    :+:   */
/*                                                    +:+ +:+         +:+     */
/*   By: webserv <webserv@student.42wolfsburg.de>   +#+  +:+       +#+        */
/*                                                +#+#+#+#+#+   +#+           */
/*   Created: 2026/09/19 by webserv                #+#    #+#                 */
/*   Updated: 2026/09/19 by webserv               ###   ########.fr           */
/*                                                                            */
/* ************************************************************************** */

#ifndef CONFIGPARSER_HPP
# define CONFIGPARSER_HPP

# include <exception>
# include <map>
# include <string>
# include <vector>
# include <stdexcept>

// ─────────────────────────────────────────────────────────────────────────────
// LocationBlock  — represents a single `location { }` block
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

    LocationBlock()
        : autoindex(false)
        , redirect_code(0)
        , client_max_body_size(0)
    {}
};

// ─────────────────────────────────────────────────────────────────────────────
// ServerBlock  — represents a single `server { }` block (one virtual host)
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

    ServerBlock()
        : port(80)
        , host("0.0.0.0")
        , client_max_body_size(1048576) // 1 MB
    {}
};

// ─────────────────────────────────────────────────────────────────────────────
// ConfigParser  — parses an NGINX-like config file into ServerBlock objects
//
// Usage:
//   ConfigParser cfg;
//   cfg.parse(argv[1]);                             // throws ConfigException on error
//   const ServerBlock*   srv = cfg.matchServer("localhost", 8080);
//   const LocationBlock* loc = cfg.findLocation(*srv, "/cgi-bin/calc.py");
// ─────────────────────────────────────────────────────────────────────────────
class ConfigParser
{
public:
    // ── Exception type ────────────────────────────────────────────────────
    // Thrown by parse() on any syntax or semantic error.
    class ConfigException : public std::exception
    {
    public:
        explicit ConfigException(const std::string& msg) : _msg(msg) {}
        virtual ~ConfigException() throw() {}
        virtual const char* what() const throw() { return _msg.c_str(); }

    private:
        std::string _msg;
    };

    ConfigParser();
    ~ConfigParser();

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
    const ServerBlock*   matchServer(const std::string& host, int port) const;

    // findLocation():
    //   Longest-prefix match of `uri_path` against all location paths in `srv`.
    //   Returns NULL if no location matches.
    const LocationBlock* findLocation(const ServerBlock& srv,
                                      const std::string& uri_path) const;

private:
    // Non-copyable
    ConfigParser(const ConfigParser&);
    ConfigParser& operator=(const ConfigParser&);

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
    std::vector<ServerBlock> _servers;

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

#endif // CONFIGPARSER_HPP
