### 💡 **What is the difference between a CGI POST and GET Request**?
&emsp;The difference is strictly how **input** goes **into** the script.
  - **GET:** Input arrives from the url and is passed through the QUERY_STRING env variable (or argv[])
  - **POST:** Input arrives from the Request body and is passed to the script via stdin (pipe).\
&emsp;How **output** comes **out** is identical.
  - **Both** simply write to stdout through the pipe, of course in the **valid RFC CGI format** (CGI Header, empty line and the cgi response body). The Server creates the full HTTP Response with that.
<br>
<br>

### 💡 **Get is very limited**
- A URL can NOT hold a 50 MB video or a high-resolution PDF. Browsers, Routers and Servers usually put URL Limit between (2-8 KB).
- GET leaks sensitive data: Anything in a URL string is automatically readable:
  - Displayed on screen to anyone looking over a user's shoulder.
  - Stored in plaintext inside browser history.
  - Logged in access log files across every proxy, router, and server.
<br>
<br>

### 💡 **Why cant the internet just use the POST Method then?**
&emsp;**URLs, Links, and Bookmarks Would Stop Working! The Internet would collapse**\
Because then the url would not store the information anymore, it would be hidden inside the actual HTTP Request when you click enter in the Browser. You could not copy/paste a link to a specific article, email a product page to a friend, or bookmark a search query.\
Browsers treat GET as idempotent (doing it once is the same as doing it ten times). If your connection drops while loading an article, the browser automatically re-requests it, or, if you hit "Refresh", it simply reloads the page.
If everything was a POST request, every time you hit "Refresh" or clicked "Back", your browser would freeze and pop up a warning: "Are you sure you want to resubmit this form? Data will be resent."
<br>
<br>

### 💡 **What are Get and Post used for then?**
&emsp;**GET** is when the user is asking the script to calculate, find, or display something based on small parameters, without modifying data/server state (= safe, read only, Idempotent).
&emsp;**POST** is when the user is asking the script to save, upload, authenticate, or alter data, or when the payload is too large/complex for a URL. (potentially unsafe, non-idempotent)
  - **not "idempotent":** Sending the exact same request 5 times will likely cause 5 separate actions (e.g., creating 5 identical blog comments or charging an account 5 times). This is why browsers warn you with "Are you sure you want to resubmit this form?" if you refresh after submitting.
<br>
<br>

### 💡 **Are CGI requeste more often Post or Get requests?**

&emsp;In the history and real-world usage of CGI, GET requests are much more common than POST requests, though both are fundamental parts of the CGI model.
<br>
<br>

### 💡 **Why are CGI GET requests more common?**

Because users read and browse web pages far more frequently than they submit data.
- Searching a catalog  (/cgi-bin/catalog.py?query=keyboard&category=electronics)
- viewing a user profile (cgi-bin/profile.php?user_id=1337)
- sorting a table (/cgi-bin/scores.py?sort_by=rank&order=desc)
- or clicking to page 2 of a forum (/cgi-bin/view.pl?id=42&page=2)

**Why is showing a forum page or a user profile a cgi request?**\
Because Forum or User data is dynamic and constantly changing.\
Also, the information shown might differ depending on who is viewing them (friend, admin, guest,...).
The server cannot simply store a fixed, pre-written .html on its hard drive.\
<br>
<br>

### 💡 **What are CGI Post Requests?**
CGI POST requests are used whenever data is actively saved or uploaded—like submitting a login form, posting a comment, or uploading a profile picture. While critical, these are user actions taken occasionally compared to browsing./
<br>

## 💡 **Handeling a CGI Post Request**
POST CGI tests your two-way pipe handling: 
- writing the body from the request to the script's stdin via pipe_in
- this requieres setting CONTENT_LENGTH and CONTENT_TYPE as env variable
- closing the pipe write-end properly to avoid deadlocks
- reading stdout.
They are more error prone that CGI Get requests.
<br>
<br>

### 💡 **Handeling a CGI Get Request**
GET CGI tests whether you parsed QUERY_STRING properly and read the script's stdout correctly (one-way pipe).
2 Ways to pass the Query String:
1. The Standard Way: QUERY_STRING Environment Variable
2. The Legacy Edge Case: argv via Command-Line Search
>**RFC 3875 §4.4** Command-line arguments (argv) are populated from the query string **ONLY IF** the query string **does NOT** contain an unencoded **=** (equals) sign.

<br>

### 💡**What Information from the HTTP Request do I need to execute the Script?**

| HTTP Request | GET | POST |
|---|---|---|
| **Server Responsibility** | Pass parameters via env[] | Stream body bytes through pipe to child|
| **Request Body** | None (ignored) | Raw bytes forwarded untouched to child's `stdin` |
| **`CONTENT_LENGTH`** | Omit or set to `""` | env[]: `CONTENT_LENGTH="<byte_count>"` |
| **`CONTENT_TYPE`** | Omit or set to `""` | env[]:`CONTENT_TYPE="<mime_type>"` |
| **`QUERY_STRING`** | env[]: `QUERY_STRING`= ... | `""` (unless URL explicitly has query parameters) |
| **Child `stdin` Pipe** | Not needed, close it | Required: write Body to pipe, then close write-end |
| **Child `stdout` Pipe** | Required | Required |

<br>

### 💡**In what case does a POST request have a query string?**
HTTP allows query parameters on any method.\
So your HTTP Request parser should run identically for both GET and POST.\
In many web applications, a single backend script (like index.php or api.py) handles dozens of different operations. Instead of creating 50 separate CGI files on disk, developers send requests to one central script and tell it which function to execute using a URL parameter (action=...).\
The Query String (action=delete_post) acts like a switch statement for the script.\
```
>HTTP

POST /forum.py?action=delete_post HTTP/1.1
Content-Type: application/json
Content-Length: 15

{"post_id": 42}

```

```
>HTML Example action with query string

<form method="POST" action="/submit.cgi?category=books&lang=en">
    <input type="text" name="comment" value="Great read!" />
    <button type="submit">Submit</button>
</form>

-----

>HTTP Request created:

POST /submit.cgi?category=books&lang=en HTTP/1.1
Content-Type: application/x-www-form-urlencoded
Content-Length: 19

comment=Great+read!

```