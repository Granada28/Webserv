I just wanted to test what the response needs to look like. I used these two commands to create a hello world python server and then curled the localhost port to get the response

mkdir /tmp/site && echo '<h1>Hello World</h1>' > /tmp/site/index.html
cd /tmp/site && python3 -m http.server 9001

curl -v http://localhost:9001

Output that the server gave in the terminal, what request was sent to it
Serving HTTP on 0.0.0.0 port 9001 (http://0.0.0.0:9001/) ...
127.0.0.1 - - [16/Aug/2026 22:50:33] "GET / HTTP/1.1" 200 -

Output that the curl client received

* Host localhost:9001 was resolved.
* IPv6: ::1
* IPv4: 127.0.0.1
*   Trying [::1]:9001...
* connect to ::1 port 9001 from ::1 port 55634 failed: Connection refused
*   Trying 127.0.0.1:9001...
* Connected to localhost (127.0.0.1) port 9001
> GET / HTTP/1.1
> Host: localhost:9001
> User-Agent: curl/8.5.0
> Accept: */*
> 
* HTTP 1.0, assume close after body
< HTTP/1.0 200 OK
< Server: SimpleHTTP/0.6 Python/3.12.3
< Date: Sun, 16 Aug 2026 20:50:33 GMT
< Content-type: text/html
< Content-Length: 21
< Last-Modified: Sun, 16 Aug 2026 20:49:04 GMT
< 
<h1>Hello World</h1>
* Closing connection

We can see the http request it sent with GET and then the simple response it got. Currently I am only sending the first line, which is why curl complains to me that there is missing information when I do it with my own as one can see here:

* Host localhost:9001 was resolved.
* IPv6: ::1
* IPv4: 127.0.0.1
*   Trying [::1]:9001...
* connect to ::1 port 9001 from ::1 port 42006 failed: Connection refused
*   Trying 127.0.0.1:9001...
* Connected to localhost (127.0.0.1) port 9001
> GET / HTTP/1.1
> Host: localhost:9001
> User-Agent: curl/8.5.0
> Accept: */*
> 
< HTTP/1.1 200 OK
* no chunk, no close, no size. Assume close to signal end
< 
* Closing connection
<!DOCTYPE html><html><head><title>Test</title></head><body>  <h1>Hello</h1>  <p>This is a test file.</p>  <button>Click me</button>  <p>This is a new line</p></body></html>


A curl to google for example looks like this


* Host google.com:80 was resolved.
* IPv6: 2a00:1450:4001:c13::66, 2a00:1450:4001:c13::8b, 2a00:1450:4001:c13::71, 2a00:1450:4001:c13::8a
* IPv4: 142.251.13.100, 142.251.13.101, 142.251.13.138, 142.251.13.102, 142.251.13.139, 142.251.13.113
*   Trying [2a00:1450:4001:c13::66]:80...
* Connected to google.com (2a00:1450:4001:c13::66) port 80
> GET / HTTP/1.1
> Host: google.com
> User-Agent: curl/8.5.0
> Accept: */*
> 
< HTTP/1.1 301 Moved Permanently
< Location: http://www.google.com/
< Content-Type: text/html; charset=UTF-8
< Content-Security-Policy-Report-Only: object-src 'none';base-uri 'self';script-src 'nonce-OurIReEJ6RbnkQkBGHeUtQ' 'strict-dynamic' 'report-sample' 'unsafe-eval' 'unsafe-inline' https: http:;report-uri https://csp.withgoogle.com/csp/gws/other-hp
< Date: Sun, 16 Aug 2026 20:59:54 GMT
< Expires: Tue, 15 Sep 2026 20:59:54 GMT
< Cache-Control: public, max-age=2592000
< Server: gws
< Content-Length: 219
< X-XSS-Protection: 0
< X-Frame-Options: SAMEORIGIN
< 
<HTML><HEAD><meta http-equiv="content-type" content="text/html;charset=utf-8">
<TITLE>301 Moved</TITLE></HEAD><BODY>
<H1>301 Moved</H1>
The document has moved
<A HREF="http://www.google.com/">here</A>.
</BODY></HTML>
* Connection #0 to host google.com left intact

Or like this

curl -v http://www.google.com/
* Host www.google.com:80 was resolved.
* IPv6: 2001:4860:482a:7700::, 2001:4860:4826:7700::, 2001:4860:482c:7700::, 2001:4860:482d:7700::, 2001:4860:482b:7700::, 2001:4860:4829:7700::, 2001:4860:4828:7700::, 2001:4860:4827:7700::
* IPv4: 142.251.156.119, 142.251.152.119, 142.251.153.119, 142.251.157.119, 142.251.155.119, 142.251.150.119, 142.251.151.119, 142.251.154.119
*   Trying [2001:4860:482a:7700::]:80...
* Connected to www.google.com (2001:4860:482a:7700::) port 80
> GET / HTTP/1.1
> Host: www.google.com
> User-Agent: curl/8.5.0
> Accept: */*
> 
< HTTP/1.1 200 OK
< Content-Type: text/html; charset=ISO-8859-1
< Date: Sun, 16 Aug 2026 21:03:27 GMT
< Expires: -1
< Cache-Control: private, max-age=0
< Content-Security-Policy-Report-Only: object-src 'none';base-uri 'self';script-src 'nonce-5xYYiqUlG7uRNTZb9oc3RA' 'strict-dynamic' 'report-sample' 'unsafe-eval' 'unsafe-inline' https: http:;report-uri https://csp.withgoogle.com/csp/gws/other-hp
< Server: gws
< X-XSS-Protection: 0
< X-Frame-Options: SAMEORIGIN
< Set-Cookie: AEC=AdJVEasgEHLowNnNnufL5T7ob_fQDS-rcskFe4s7IZb0_sx6jiGpCQYHww; expires=Fri, 12-Feb-2027 21:03:27 GMT; path=/; domain=.google.com; Secure; HttpOnly; SameSite=lax
< Accept-Ranges: none
< Vary: Accept-Encoding
< Transfer-Encoding: chunked
< 
<!doctype html><html itemscope="" itemtype="http://schema.org/WebPage" bla bla bla endless lines


To test the server capability to handle multiple clients at the exact same time use 

curl --parallel --parallel-immediate --parallel-max 64 http://localhost:9001 http://localhost:9001 http://localhost:9001 http://localhost:9001 http://localhost:9001 http://localhost:9001 http://localhost:9001 http://localhost:9001 http://localhost:9001 http://localhost:9001 http://localhost:9001 http://localhost:9001 http://localhost:9001 http://localhost:9001 http://localhost:9001 http://localhost:9001 http://localhost:9001 http://localhost:9001 http://localhost:9001 http://localhost:9001 http://localhost:9001 http://localhost:9001 http://localhost:9001 http://localhost:9001 http://localhost:9001 http://localhost:9001 http://localhost:9001 http://localhost:9001 http://localhost:9001 http://localhost:9001 http://localhost:9001 http://localhost:9001 http://localhost:9001 http://localhost:9001 http://localhost:9001 http://localhost:9001 http://localhost:9001 http://localhost:9001 http://localhost:9001 http://localhost:9001 http://localhost:9001 http://localhost:9001 http://localhost:9001 http://localhost:9001 http://localhost:9001 http://localhost:9001 http://localhost:9001 http://localhost:9001 http://localhost:9001 http://localhost:9001 http://localhost:9001 http://localhost:9001 http://localhost:9001 http://localhost:9001 http://localhost:9001 http://localhost:9001 http://localhost:9001 http://localhost:9001 http://localhost:9001 http://localhost:9001 http://localhost:9001 http://localhost:9001 http://localhost:9001 http://localhost:9001