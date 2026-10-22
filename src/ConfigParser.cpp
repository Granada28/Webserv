
#include "../include/ConfigParser.hpp"

#include <cctype>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <sstream>
#include <sys/stat.h>
#include <string>
#include <vector>

// ════════════════════════════════════════════════════════════════════════════
// Static utility helpers (file-scope only, not part of the class)
// ════════════════════════════════════════════════════════════════════════════

static std::string makeError(const std::string& msg, int line)
{
    std::ostringstream oss;
    oss << "Config error (line " << line << "): " << msg;
    return oss.str();
}

static void requireDirectory(const std::string& path, const std::string& directive, int line)
{
    struct stat info;
    if (stat(path.c_str(), &info) != 0 || !S_ISDIR(info.st_mode))
        throw ConfigParser::ConfigException(makeError(
            "'" + directive + "' directory does not exist or is not a directory: '" + path + "'",
            line));
}

// Parse "10M", "512K", "2G" -> bytes as size_t
static size_t parseSizeValue(const std::string& raw, int line)
{
    if (raw.empty())
        throw ConfigParser::ConfigException(makeError("empty size value", line));

    std::string digits = raw;
    size_t      mult   = 1;
    char        last   = raw[raw.size() - 1];

    if (std::isalpha(last))
    {
        digits = raw.substr(0, raw.size() - 1);
        char ul = static_cast<char>(std::toupper(last));
        if      (ul == 'K') mult = 1024UL;
        else if (ul == 'M') mult = 1024UL * 1024UL;
        else if (ul == 'G') mult = 1024UL * 1024UL * 1024UL;
        else
            throw ConfigParser::ConfigException(makeError(
                "unknown size suffix '" + std::string(1, last) + "' (use K, M or G)", line));
    }

    for (size_t i = 0; i < digits.size(); ++i)
        if (!std::isdigit(digits[i]))
            throw ConfigParser::ConfigException(makeError("invalid size value '" + raw + "'", line));

    if (digits.empty())
        throw ConfigParser::ConfigException(makeError("invalid size value '" + raw + "'", line));

    size_t val = static_cast<size_t>(std::atol(digits.c_str()));
    return val * mult;
}

// Parse "host:port" or just "port"
static void parseListenValue(const std::string& raw, int line,
                              std::string& host, int& port)
{
    size_t      colon = raw.find(':');
    std::string portStr;

    if (colon != std::string::npos)
    {
        host    = raw.substr(0, colon);
        portStr = raw.substr(colon + 1);
    }
    else
    {
        host    = "0.0.0.0";
        portStr = raw;
    }

    for (size_t i = 0; i < portStr.size(); ++i)
        if (!std::isdigit(portStr[i]))
            throw ConfigParser::ConfigException(makeError("invalid port '" + portStr + "'", line));

    port = std::atoi(portStr.c_str());
    if (port < 1 || port > 65535)
        throw ConfigParser::ConfigException(makeError(
            "port " + portStr + " out of range (1-65535)", line));
}

static bool isValidMethod(const std::string& m)
{
    return m == "GET" || m == "POST" || m == "DELETE";
}


static Directive toDirective(const std::string& s)
{
    // --- server-level directives ---
    if (s == "listen")              return DIR_LISTEN;
    if (s == "server_name")         return DIR_SERVER_NAME;
    if (s == "root")                return DIR_ROOT;
    if (s == "client_max_body_size") return DIR_CLIENT_MAX_BODY_SIZE;
    if (s == "error_page")          return DIR_ERROR_PAGE;
    if (s == "location")            return DIR_LOCATION;
    // --- location-level directives ---
    if (s == "allowed_methods")     return DIR_ALLOWED_METHODS;
    if (s == "index")               return DIR_INDEX;
    if (s == "autoindex")           return DIR_AUTOINDEX;
    if (s == "upload_store")        return DIR_UPLOAD_STORE;
    if (s == "cgi_pass")            return DIR_CGI_PASS;
    if (s == "cgi_ext")             return DIR_CGI_EXT;
    if (s == "return")              return DIR_RETURN;
    return DIR_UNKNOWN;
}

// ════════════════════════════════════════════════════════════════════════════
// ConfigParser — constructor / destructor
// ════════════════════════════════════════════════════════════════════════════

ConfigParser::ConfigParser() : _pos(0) {}
ConfigParser::~ConfigParser() {}

// ════════════════════════════════════════════════════════════════════════════
// ConfigParser::tokenize
// Reads the raw source string and fills _tokens.
// ════════════════════════════════════════════════════════════════════════════

void ConfigParser::tokenize(const std::string& src)
{
    _tokens.clear();
    size_t i    = 0;
    int    line = 1;

    while (i < src.size())
    {
        char c = src[i];

        // Skip whitespace
        if (c == '\n') { ++line; ++i; continue; }
        if (std::isspace(c)) { ++i; continue; }

        // Skip # comments
        if (c == '#')
        {
            while (i < src.size() && src[i] != '\n')
                ++i;
            continue;
        }

        if (c == '{') { _tokens.push_back(Token(TOK_OPEN_BRACE,  "{", line)); ++i; continue; }
        if (c == '}') { _tokens.push_back(Token(TOK_CLOSE_BRACE, "}", line)); ++i; continue; }
        if (c == ';') { _tokens.push_back(Token(TOK_SEMICOLON,   ";", line)); ++i; continue; }

        // Word token (quoted or unquoted)
        std::string word;
        if (c == '"' || c == '\'')
        {
            char quote = c;
            ++i;
            while (i < src.size() && src[i] != quote)
            {
                if (src[i] == '\n') ++line;
                word += src[i++];
            }
            if (i < src.size()) ++i; // consume closing quote
        }
        else
        {
            while (i < src.size() && !std::isspace(src[i]) &&
                   src[i] != '{' && src[i] != '}' && src[i] != ';' && src[i] != '#')
                word += src[i++];
        }
        if (!word.empty())
            _tokens.push_back(Token(TOK_WORD, word, line));
    }
    _tokens.push_back(Token(TOK_EOF, "", line));
}

// ════════════════════════════════════════════════════════════════════════════
// ConfigParser — token access helpers
// ════════════════════════════════════════════════════════════════════════════

const ConfigParser::Token& ConfigParser::peek() const
{
    return _tokens[_pos];
}

ConfigParser::Token ConfigParser::nextToken()
{
    Token t = _tokens[_pos];
    if (t.type != TOK_EOF) ++_pos;
    return t;
}

ConfigParser::Token ConfigParser::consume(TokenType expected)
{
    Token t = nextToken();
    if (t.type != expected)
    {
        std::string got;
        if      (t.type == TOK_OPEN_BRACE)  got = "'{'";
        else if (t.type == TOK_CLOSE_BRACE) got = "'}'";
        else if (t.type == TOK_SEMICOLON)   got = "';'";
        else if (t.type == TOK_EOF)          got = "end of file";
        else                                 got = "'" + t.value + "'";

        std::string exp;
        if      (expected == TOK_OPEN_BRACE)  exp = "'{'";
        else if (expected == TOK_CLOSE_BRACE) exp = "'}'";
        else if (expected == TOK_SEMICOLON)   exp = "';'";
        else                                   exp = "a word";

        throw ConfigException(makeError("expected " + exp + ", got " + got, t.line));
    }
    return t;
}

// Collect all WORD tokens until ';', consume the ';', return values.
std::vector<std::string> ConfigParser::collectArgs(int& outLine)
{
    std::vector<std::string> args;
    outLine = peek().line;
    while (peek().type == TOK_WORD)
        args.push_back(nextToken().value);
    consume(TOK_SEMICOLON);
    return args;
}

// ════════════════════════════════════════════════════════════════════════════
// ConfigParser::runParser
// Top-level loop: expects zero or more `server { }` blocks.
// ════════════════════════════════════════════════════════════════════════════

std::vector<ServerBlock> ConfigParser::runParser()
{
    std::vector<ServerBlock> servers;

    while (peek().type != TOK_EOF)
    {
        Token t = consume(TOK_WORD);
        if (t.value != "server")
            throw ConfigException(makeError(
                "expected 'server', got '" + t.value + "'", t.line));
        servers.push_back(parseServer());
    }

    if (servers.empty())
        throw ConfigException(makeError("config file has no server blocks", 0));

    return servers;
}

// ════════════════════════════════════════════════════════════════════════════
// ConfigParser::parseServer
// Parses one `server { ... }` block.
// ════════════════════════════════════════════════════════════════════════════

ServerBlock ConfigParser::parseServer()
{
    ServerBlock srv;
    srv.port               = 80;
    srv.host               = "0.0.0.0";
    srv.client_max_body_size = 1048576; // 1 MB
    bool hasListen = false;

    consume(TOK_OPEN_BRACE);

    while (peek().type != TOK_CLOSE_BRACE)
    {
        if (peek().type == TOK_EOF)
            throw ConfigException(makeError("unexpected end of file in server block", peek().line));

        Token key = consume(TOK_WORD);
        int   argLine;

        switch (toDirective(key.value))
        {
        case DIR_LISTEN:
        {
            if (hasListen)
                throw ConfigException(makeError("duplicate 'listen' directive", key.line));
            std::vector<std::string> args = collectArgs(argLine);
            if (args.empty())
                throw ConfigException(makeError("'listen' requires a value", key.line));
            parseListenValue(args[0], key.line, srv.host, srv.port);
            hasListen = true;
            break;
        }
        case DIR_SERVER_NAME:
        {
            std::vector<std::string> args = collectArgs(argLine);
            for (size_t i = 0; i < args.size(); ++i)
                srv.server_names.push_back(args[i]);
            break;
        }
        case DIR_ROOT:
        {
            std::vector<std::string> args = collectArgs(argLine);
            if (args.empty())
                throw ConfigException(makeError("'root' requires a path", key.line));
            if (!srv.root.empty())
                throw ConfigException(makeError("duplicate 'root' directive", key.line));
            requireDirectory(args[0], "root", key.line);
            srv.root = args[0];
            break;
        }
        case DIR_CLIENT_MAX_BODY_SIZE:
        {
            std::vector<std::string> args = collectArgs(argLine);
            if (args.empty())
                throw ConfigException(makeError("'client_max_body_size' requires a value", key.line));
            srv.client_max_body_size = parseSizeValue(args[0], key.line);
            break;
        }
        case DIR_ERROR_PAGE:
        {
            std::vector<std::string> args = collectArgs(argLine);
            if (args.size() < 2)
                throw ConfigException(makeError("'error_page' requires code(s) and a path", key.line));
            std::string path = args.back();
            for (size_t i = 0; i < args.size() - 1; ++i)
            {
                for (size_t j = 0; j < args[i].size(); ++j)
                    if (!std::isdigit(args[i][j]))
                        throw ConfigException(makeError(
                            "invalid error code '" + args[i] + "'", key.line));
                int code = std::atoi(args[i].c_str());
                if (code < 300 || code > 599)
                    throw ConfigException(makeError(
                        "error_page code " + args[i] + " out of range (300-599)", key.line));
                srv.error_pages[code] = path;
            }
            break;
        }
        case DIR_LOCATION:
        {
            if (peek().type != TOK_WORD)
                throw ConfigException(makeError("'location' requires a path", key.line));
            std::string locPath = nextToken().value;
            srv.locations.push_back(parseLocation(locPath));
            break;
        }
        default:
        {
            std::cerr << "Config warning (line " << key.line
                      << "): unknown server directive '" << key.value << "', ignoring.\n";
            while (peek().type == TOK_WORD) nextToken();
            consume(TOK_SEMICOLON);
            break;
        }
        }
    }

    consume(TOK_CLOSE_BRACE);

    if (!hasListen)
        throw ConfigException(makeError("server block is missing 'listen' directive", 0));

    return srv;
}

// ════════════════════════════════════════════════════════════════════════════
// ConfigParser::parseLocation
// Parses one `location <path> { ... }` block.
// ════════════════════════════════════════════════════════════════════════════

LocationBlock ConfigParser::parseLocation(const std::string& path)
{
    LocationBlock loc;
    loc.path               = path;
    loc.autoindex           = false;
    loc.redirect_code       = 0;
    loc.client_max_body_size = 0;

    consume(TOK_OPEN_BRACE);

    while (peek().type != TOK_CLOSE_BRACE)
    {
        if (peek().type == TOK_EOF)
            throw ConfigException(makeError("unexpected end of file in location block", peek().line));

        Token key = consume(TOK_WORD);
        int   argLine;

        switch (toDirective(key.value))
        {
        case DIR_ALLOWED_METHODS:
        {
            std::vector<std::string> args = collectArgs(argLine);
            if (args.empty())
                throw ConfigException(makeError("'allowed_methods' requires at least one method", key.line));
            for (size_t i = 0; i < args.size(); ++i)
            {
                if (!isValidMethod(args[i]))
                    throw ConfigException(makeError(
                        "unknown HTTP method '" + args[i] + "' (allowed: GET POST DELETE)", key.line));
                loc.allowed_methods.push_back(args[i]);
            }
            break;
        }
        case DIR_ROOT:
        {
            std::vector<std::string> args = collectArgs(argLine);
            if (args.empty())
                throw ConfigException(makeError("'root' requires a path", key.line));
            requireDirectory(args[0], "root", key.line);
            loc.root = args[0];
            break;
        }
        case DIR_INDEX:
        {
            std::vector<std::string> args = collectArgs(argLine);
            if (args.empty())
                throw ConfigException(makeError("'index' requires a filename", key.line));
            loc.index = args[0];
            break;
        }
        case DIR_AUTOINDEX:
        {
            std::vector<std::string> args = collectArgs(argLine);
            if (args.empty())
                throw ConfigException(makeError("'autoindex' requires 'on' or 'off'", key.line));
            if (args[0] == "on")
                loc.autoindex = true;
            else if (args[0] == "off")
                loc.autoindex = false;
            else
                throw ConfigException(makeError(
                    "invalid 'autoindex' value '" + args[0] + "' (use 'on' or 'off')", key.line));
            break;
        }
        case DIR_UPLOAD_STORE:
        {
            std::vector<std::string> args = collectArgs(argLine);
            if (args.empty())
                throw ConfigException(makeError("'upload_store' requires a path", key.line));
            requireDirectory(args[0], "upload_store", key.line);
            loc.upload_store = args[0];
            break;
        }
        case DIR_CGI_PASS:
        {
            std::vector<std::string> args = collectArgs(argLine);
            if (args.empty())
                throw ConfigException(makeError("'cgi_pass' requires an interpreter path", key.line));
            loc.cgi_pass = args[0];
            break;
        }
        case DIR_CGI_EXT:
        {
            std::vector<std::string> args = collectArgs(argLine);
            if (args.empty())
                throw ConfigException(makeError("'cgi_ext' requires a file extension", key.line));
            loc.cgi_ext = (args[0][0] != '.') ? "." + args[0] : args[0];
            break;
        }
        case DIR_CLIENT_MAX_BODY_SIZE:
        {
            std::vector<std::string> args = collectArgs(argLine);
            if (args.empty())
                throw ConfigException(makeError("'client_max_body_size' requires a value", key.line));
            loc.client_max_body_size = parseSizeValue(args[0], key.line);
            break;
        }
        case DIR_RETURN:
        {
            std::vector<std::string> args = collectArgs(argLine);
            if (args.size() < 2)
                throw ConfigException(makeError("'return' requires a status code and a URL", key.line));
            for (size_t j = 0; j < args[0].size(); ++j)
                if (!std::isdigit(args[0][j]))
                    throw ConfigException(makeError(
                        "invalid redirect code '" + args[0] + "'", key.line));
            int code = std::atoi(args[0].c_str());
            if (code < 300 || code > 599)
                throw ConfigException(makeError(
                    "return code " + args[0] + " out of range (300-599)", key.line));
            loc.redirect_code = code;
            loc.redirect_url  = args[1];
            break;
        }
        default:
        {
            std::cerr << "Config warning (line " << key.line
                      << "): unknown location directive '" << key.value << "', ignoring.\n";
            while (peek().type == TOK_WORD) nextToken();
            consume(TOK_SEMICOLON);
            break;
        }
        }
    }

    consume(TOK_CLOSE_BRACE);
    return loc;
}

// ════════════════════════════════════════════════════════════════════════════
// ConfigParser — public interface
// ════════════════════════════════════════════════════════════════════════════

void ConfigParser::parse(const std::string& path)
{
    // 1. Read file
    std::ifstream file(path.c_str());
    if (!file.is_open())
        throw ConfigException("cannot open config file: '" + path + "'");

    std::ostringstream buf;
    buf << file.rdbuf();
    std::string src = buf.str();

    // 2. Tokenize into _tokens
    tokenize(src);

    // 3. Parse token stream into _servers
    _pos     = 0;
    _servers = runParser();

    // A server name must identify only one virtual host on a given port.
    for (size_t i = 0; i < _servers.size(); ++i)
    {
        for (size_t j = i + 1; j < _servers.size(); ++j)
        {
            if (_servers[i].port != _servers[j].port)
                continue;
            for (size_t k = 0; k < _servers[i].server_names.size(); ++k)
            {
                for (size_t l = 0; l < _servers[j].server_names.size(); ++l)
                {
                    if (_servers[i].server_names[k] == _servers[j].server_names[l])
                    {
                        std::ostringstream message;
                        message << "duplicate server_name '" << _servers[i].server_names[k]
                                << "' on port " << _servers[i].port;
                        throw ConfigException(makeError(message.str(), 0));
                    }
                }
            }
        }
    }
}

const std::vector<ServerBlock>& ConfigParser::getServers() const
{
    return _servers;
}

// matchServer():
//   Priority: exact server_name+port > first server on port
const ServerBlock* ConfigParser::matchServer(const std::string& host, int port) const
{
    const ServerBlock* fallback = NULL;

    for (size_t i = 0; i < _servers.size(); ++i)
    {
        const ServerBlock& srv = _servers[i];
        if (srv.port != port)
            continue;

        if (fallback == NULL)
            fallback = &srv;

        const std::vector<std::string>& names = srv.server_names;
        for (size_t j = 0; j < names.size(); ++j)
        {
            if (names[j] == host)
                return &srv;
        }
    }
    return fallback;
}


// If an incoming request matches no location block, use server level root and methods
// must assume uri path is only parsed if starts with a '/' 
const LocationBlock* ConfigParser::findLocation(const ServerBlock& srv, const std::string& uri_path)
{
    const LocationBlock* best    = NULL;
    size_t               bestLen = 0;

    for (size_t i = 0; i < srv.locations.size(); ++i)
    {
        const LocationBlock& loc = srv.locations[i];
        const std::string&   p   = loc.path;

        if(p.empty() || p.size() < bestLen)
            continue;

        if (uri_path.size() < p.size())
            continue;
        
        // Does uri_path start with p? (compare more efficient than substr)
        if (uri_path.compare(0, p.size(), p) != 0)
            continue;

        // if (uri_path.size() < p.size())  // Already handled by the check above // Comment out if we want real ngnix behaviour because loc=/img does match uri=/images/cat.png in nginx,
        //      continue;
        // if (uri_path.substr(0, p.size()) != p) //substr would allocate a temp std::string
        //     continue;
        // if (p.size() < uri_path.size() && uri_path[p.size()] != '/') // Non Ngnix behaviour. Makes uri=/folder/file.txt with p=/fol a non match. Need to think about that
        //     continue;

        if (p.size() >= bestLen)
        {
            bestLen = p.size();     // EG uri="imgColor/cat.png": p="/img" will match but p="/imgColor" will win
            best    = &loc;
        }
    }
    std::cout << "[DEBUG] Requested URI: '" << uri_path 
              << "' -> Matched location: " << (best ? best->path : "NULL") << std::endl;
    //exit(0); // For testing, exit after parsing the request line. In production, you would continue processing.
    return best;
}

void ConfigParser::printConfig() const
{
    std::cout << "Parsed configuration:\n";
    for (size_t i = 0; i < _servers.size(); ++i)
    {
        const ServerBlock& srv = _servers[i];
        std::cout << "Server " << i + 1 << ":\n";
        std::cout << "  Listen: " << srv.host << ":" << srv.port << "\n";
        std::cout << "  Server Names: ";
        for (size_t j = 0; j < srv.server_names.size(); ++j)
            std::cout << srv.server_names[j] << " ";
        std::cout << "\n";
        std::cout << "  Root: " << srv.root << "\n";
        std::cout << "  Client Max Body Size: " << srv.client_max_body_size << "\n";
        std::cout << "  Error Pages:\n";
        for (std::map<int, std::string>::const_iterator it = srv.error_pages.begin();
             it != srv.error_pages.end(); ++it)
        {
            std::cout << "    " << it->first << ": " << it->second << "\n";
        }
        std::cout << "  Locations:\n";
        for (size_t j = 0; j < srv.locations.size(); ++j)
        {
            const LocationBlock& loc = srv.locations[j];
            std::cout << "    Location Path: " << loc.path << "\n";
            std::cout << "      Root: " << loc.root << "\n";
            std::cout << "      Index: " << loc.index << "\n";
            std::cout << "      Autoindex: " << (loc.autoindex ? "on" : "off") << "\n";
            std::cout << "      Upload Store: " << loc.upload_store << "\n";
            std::cout << "      CGI Pass: " << loc.cgi_pass << "\n";
            std::cout << "      CGI Ext: " << loc.cgi_ext << "\n";
            std::cout << "      Client Max Body Size: "
                      << (loc.client_max_body_size ? loc.client_max_body_size : srv.client_max_body_size) 
                      << "\n"; // If location doesn't specify, use server's value
            if (loc.redirect_code > 0)
                std::cout << "      Redirect: (" << loc.redirect_code << ") " << loc.redirect_url << "\n";
            std::cout << "      Allowed Methods: ";
            for (size_t k = 0; k < loc.allowed_methods.size(); ++k)
                std::cout << loc.allowed_methods[k] << " ";
            std::cout << "\n";
        }
        std::cout << "  Default Methods: ";
        for (size_t j = 0; j < srv.defaultMethods.size(); ++j)
            std::cout << srv.defaultMethods[j] << " ";  
        std::cout << "\n";
    }
}   