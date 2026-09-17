#include "cgi.hpp"

int main(){

    printf("Hello");

    return 1;

}

/* CGI Config setup example

location /cgi-bin {
        # Defines the HTTP methods accepted
        allow_methods GET POST;

        # Maps extension -> absolute binary path
        cgi_pass .py /usr/bin/python3;
        cgi_pass .sh /bin/bash;
        cgi_pass .php /usr/bin/php-cgi;

        # Standard file serving options
        autoindex on;
    }


*/


//example that one Server can host multiple server{} blocks

```
server {
    listen 80;
    server_name siteA.com;
    root /var/www/cats;
}

server {
    listen 80;
    server_name siteB.com;
    root /var/www/tech;
}
```