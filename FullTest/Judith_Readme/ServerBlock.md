
# Assign the Default Block at accept()

If you hardcode your maximum header size limit (e.g., 8 KB) and your connection timeout duration in ypur code, you do not need to assign a ServerBlock at accept().\

### But what about if the client disconnects, times out, or sends an unparseable request line (e.g. 400 Bad Request or 414 URI Too Long), you need a server block already in place to serve the correct error_page 400.html.


# Virtual Hosting
Finding the matching server block via the Host header.
Two websites can share the same IP address (same server) and port. So the port is not enough to identifiy the ServerBLock. The domain name given in the HostHeader is needed!.

```
Config file:
Server Block 1
server {
    listen 8080;
    server_name cats.com;
    root /var/www/cats;
    index index.html;
    client_max_body_size 2M;
}

Server Block 2
server {
    listen 8080;
    server_name dogs.com;
    root /var/www/dogs;
    index dogs_rule.html;
    client_max_body_size 50M;
}
```

## Why find ServerBlock after parsing the Headers and before getting the body?
To get: **client_max_body_size:** from ConfigFile. (If none is given, set a default one hardcoded.)

The subject explicitly requires you to limit client body sizes and for it  to be configurable per server/route in the ConfigFile.\
If a request body exceeds this limit, your server must immediately abort or reject it with 413 Payload Too Large.

## What about other max_sizes?
**client_header_buffer_size**
The subject **does not** require this directive.\
You can simply use a reasonable hardcoded internal buffer (e.g., standard 4 KB or 8 KB buffer limit for headers).

# New additions

Der Http Parser bekommt eine neue function: resolver_Server
	dies wird gerufen, wenn die RequestLine geparst ist!
	-> Client Struct bekommt eine neue variable: 
		client_header_buffer_size
		client_max_body_size
		client_header_timeout





# other topic


//// ALIAS _ ROOT Config FILE

/*
1.
You have your CGI script located in a directory on your machine:
/var/www/my_scripts/
└── echo.py

2.
The Config File Written by an Evaluator
The evaluator wants any URL starting with /cgi-bin/ to run scripts inside /var/www/my_scripts/

location /cgi-bin/ {
    root /var/www/my_scripts;
    cgiPath /usr/bin/python3;
}

3.
A browser or curl requests:
GET /cgi-bin/echo.py HTTP/1.1
    - Configured Location.path: /cgi-bin/
    - Target URI: /cgi-bin/echo.py
    - Configured Location.Root: /var/www/my_scripts

    if root was named alias; you can start a logic that takes away "/cgi-bin/" from /cgi-bin/echo.py



The 3 Options You Have
Option A: Pure Nginx Compliance (No alias)

    Keep strict Nginx root behavior: path = root + uri.

    Catch: You must supply your own test config files during evaluation and explain to your peers: "Our server follows strict RFC and Nginx standards, where root appends the URI. If you want /cgi-bin/test.py, the filesystem must match root/cgi-bin/test.py."

    This is 100% compliant with the subject, but requires you to defend it against confused peers.

Option B: Support both root and alias (Cleanest)

    Keep root doing standard concatenation (root + uri).

    Add a simple alias directive that does replacement (alias + (uri - location)).

    Takes about 10 lines of parsing code, eliminates ambiguity, and gives you bonus credibility for understanding Nginx internals.

    std::string resolvePath(const LocationBlock& loc, const ServerBlock& srv, const std::string& uriPath) {
    // 1. If alias is defined, REPLACE the location prefix
    if (!loc.alias.empty()) {
        std::string relativePath = uriPath.substr(loc.path.length()); 
        return loc.alias + relativePath;
    }

    // 2. Otherwise fall back to root (APPEND the full URI)
    std::string root = !loc.root.empty() ? loc.root : srv.root;
    return root + uriPath;
}

Option C: Make root "Smart" (The Pragmatic 42 Way)
    -Only support root, but detect if the location prefix is already included at the end of the root path:
    // If root already ends with "/cgi-bin", don't append "/cgi-bin" twice
    if (loc.root.length() >= loc.path.length() &&
        loc.root.substr(loc.root.length() - loc.path.length()) == loc.path) {
        return loc.root + uriPath.substr(loc.path.length());
    }
    return loc.root + uriPath;
*/