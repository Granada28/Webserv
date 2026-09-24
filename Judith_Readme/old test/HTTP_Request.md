

GET Request

```
HTTP

GET /cgi-bin/calc.py?a=10&b=25&op=add HTTP/1.1\r\n
Host: localhost:8080\r\n
User-Agent: curl/7.88.1\r\n
Accept: */*\r\n
\r\n
```

POST Request
```
POST /cgi-bin/calc.py HTTP/1.1\r\n
Host: localhost:8080\r\n
User-Agent: Mozilla/5.0\r\n
Content-Type: application/x-www-form-urlencoded\r\n
Content-Length: 17\r\n
Connection: close\r\n
\r\n
a=10&b=25&op=add
```