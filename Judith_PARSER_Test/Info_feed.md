## What errors can occur when receiving HTTP Requests to a CLient Socket fd?

> ssize_t rval = recv(cli._client_fd, buf, sizeof(buf), 0);

1. Resource Exhaustion & Memory Abuse (DoS Vectors)
If a client sends data continuously without ever sending the expected delimiter, your buffer will grow until the operating system kills your process.
    - URI / Request Line Too Long
    - Headers Too Large
    - Payload Too Large

2. Ambiguity & Request Smuggling Conflicts
    - Both Transfer-Encoding and Content-Length Present
    - Conflicting or Duplicate Content-Length Headers
    - Invalid or Unsupported Transfer-Encoding

3. Chunked Framing & Decoding Faults
    - Parsing Transfer-Encoding: chunked introduces distinct error conditions during PS_BODY_CHUNKED:
      -Malformed Hex Chunk Size, Integer Overflow. Missing Chunk Boundary CRLF, unexpected semicolons, null bytes, or malformed chunk extensions

4. Semantic & Protocol Version Violations
    - Missing Mandatory Host Header
    - Unsupported HTTP Version

## What do I do when i receive a malformed HTTP Request (Syntax of Protocol?)

Do not try to skip past it to parse subsequent requests.\
**If one request line itself is invalid, anything following this cannot be interpreted.**
What to do:
    - Set the parser state to PS_ERROR and stop consuming bytes.
    - Send an error response:
        Include the header Connection: close in the response to inform the client that no further requests will be processed on this socket.
    - Close the TCP socket immediately after writing the error response.

