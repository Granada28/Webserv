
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