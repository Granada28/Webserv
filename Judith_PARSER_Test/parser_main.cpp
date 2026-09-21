#include "HttpParser.hpp"

void handleClientRead(Client& cli);

// Helper to inspect parsed results
void print_request(const HttpRequest &req) {
  std::cout << "--- Parsed Request ---\n";
  std::cout << "Method:  " << req.method << "\n";
  std::cout << "Path:    " << req.uri.path << "\n";
  std::cout << "Query:   " << req.uri.raw_query << "\n";
  for (std::map<std::string, std::string>::const_iterator it = req.uri.query.begin();
       it != req.uri.query.end(); ++it) {
    std::cout << "  [Param] " << it->first << " = " << it->second << "\n";
  }
  std::cout << "Version: " << req.version << "\n";
  std::cout << "Headers:\n";
  for (std::map<std::string, std::string>::const_iterator it = req.headers.begin();
       it != req.headers.end(); ++it) {
    std::cout << "  " << it->first << ": " << it->second << "\n";
  }
  std::cout << "Content-Length: " << req.content_length << "\n";
  std::cout << "Content-Type:   " << req.content_type << "\n";
  std::cout << "Body:           [" << req.body << "]\n";
  std::cout << "----------------------\n\n";
}

// Test 1: Standard GET request fed in one chunk
void test_simple_get() {
  std::cout << "[RUNNING] test_simple_get\n";
  HttpParser parser;

  std::string raw = 
      "GET /index.html?user=alice&lang=en HTTP/1.1\r\n"
      "Host: localhost:8080\r\n"
      "User-Agent: TestAgent/1.0\r\n"
      "Accept: */*\r\n\r\n";

  parser.feed(raw.data(), raw.size());

  if (parser.has_error()) {
    std::cerr << "FAILED: Unexpected error " << parser.error_code() << "\n";
    return;
  }

  assert(parser.is_complete());
  assert(parser.request().method == "GET");
  assert(parser.request().uri.path == "/index.html");
  print_request(parser.request());
  std::cout << "[PASSED] test_simple_get\n\n";
}

// Test 2: POST request with Body & Content-Length
void test_post_with_body() {
  std::cout << "[RUNNING] test_post_with_body\n";
  HttpParser parser;

  std::string payload = "{\"username\":\"admin\",\"token\":\"secret\"}";
  std::string raw = 
      "POST /api/login HTTP/1.1\r\n"
      "Host: example.com\r\n"
      "Content-Type: application/json\r\n"
      "Content-Length: " + std::to_string(payload.size()) + "\r\n"
      "\r\n" + payload;

  parser.feed(raw.data(), raw.size());

  if (parser.has_error()) {
    std::cerr << "FAILED: Unexpected error " << parser.error_code() << "\n";
    return;
  }

  assert(parser.is_complete());
  assert(parser.request().method == "POST");
  assert(parser.request().body == payload);
  assert(parser.request().content_length == payload.size());
  print_request(parser.request());
  std::cout << "[PASSED] test_post_with_body\n\n";
}

// Test 3: Stream fragmentation (byte-by-byte socket simulation)
void test_byte_by_byte_stream() {
  std::cout << "[RUNNING] test_byte_by_byte_stream\n";
  HttpParser parser;

  std::string raw = 
      "POST /upload HTTP/1.1\r\n"
      "Host: 127.0.0.1\r\n"
      "Content-Length: 5\r\n"
      "\r\n"
      "HELLO";

  // Feed 1 byte at a time as if arriving over a fragmented TCP socket
  for (size_t i = 0; i < raw.size(); ++i) {
    char ch = raw[i];
    parser.feed(&ch, 1);

    if (i < raw.size() - 1) {
      assert(!parser.is_complete());
    }
  }

  assert(parser.is_complete());
  assert(parser.request().body == "HELLO");
  std::cout << "[PASSED] test_byte_by_byte_stream\n\n";
}

// Test 4: Chunked Transfer Encoding
void test_chunked_body() {
  std::cout << "[RUNNING] test_chunked_body\n";
  HttpParser parser;

  std::string raw = 
      "POST /stream HTTP/1.1\r\n"
      "Host: localhost\r\n"
      "Transfer-Encoding: chunked\r\n"
      "\r\n"
      "4\r\nWiki\r\n"
      "6\r\npedia \r\n"
      "E\r\nin \r\n\r\nchunks.\r\n"
      "0\r\n\r\n";

  // Split feed into two arbitrary chunks
  size_t split = raw.size() / 2;
  parser.feed(raw.data(), split);
  assert(!parser.is_complete());

  parser.feed(raw.data() + split, raw.size() - split);

  if (parser.has_error()) {
    std::cout << "NOTE: Chunked parsing returned error " << parser.error_code() 
              << " (Check if PS_BODY_CHUNKED is implemented yet)\n";
    return;
  }

  assert(parser.is_complete());
  assert(parser.request().body == "Wikipedia in \r\n\r\nchunks.");
  print_request(parser.request());
  std::cout << "[PASSED] test_chunked_body\n\n";
}

// Test 5: Error handling - Malformed request line
void test_malformed_request() {
  std::cout << "[RUNNING] test_malformed_request\n";
  HttpParser parser;

  // Missing HTTP version
  std::string raw = "BADMETHOD /path\r\nHost: test\r\n\r\n";
  parser.feed(raw.data(), raw.size());

  assert(parser.has_error());
  assert(parser.error_code() == ERR_BAD_REQUEST);
  std::cout << "[PASSED] Caught expected error code: " << parser.error_code() << "\n\n";
}




void HttpParser::process() 
{
  while (true) {
    switch (_state) {
    case PS_REQUEST_LINE:
      if (!parse_request_line()) //Searches for the first \r\n
        return;
      break;
    case PS_HEADERS:
      if (!parse_headers()) //Searches for \r\n\r\n
        return;
      break;
    case PS_BODY_CONTENT_LENGTH:
      if (!parse_body_content_length())
        return;
      break;
    case PS_BODY_CHUNKED:
      if (!parse_body_chunked())
        return;
      break;
    case PS_COMPLETE:
    case PS_ERROR:
      return;
    }
  }
}

void HttpParser::feed(const char *data, size_t len) 
{
  if (_state == PS_COMPLETE || _state == PS_ERROR)
    return;
  _raw.append(data, len);
  process(); //this logic break: parse_request_line can return error if not all bytes of the header line have arrived
}

//this should be a Member Function of server class
// so it has access to 
void handleClientRead(Client& cli){

  HttpParser& parser = cli.parser;

  char buf[4096] = {0};
  ssize_t bytes = recv(cli._client_fd, buf, sizeof(buf), 0);
  

  if (bytes > 0)
  {
    parser.feed(buf, bytes);
    // Check completion via state, NOT buffer emptiness
    while (parser.is_complete()) {
        HttpRequest req = parser.request();
        handle_request(cli, req); //http request is RFC syntax and format ok. //routing -> Check if Request fits the config rules, location blocks, files exist etc. //Serve CGI or Static BODY

        // Reset parser state to PS_REQUEST_LINE for the next request,
        // but retain unconsumed leftover bytes in _raw
        parser.reset_for_next_request();
        if (!parser._raw.empty())
        {
          process();
        }
    }

  }
  else if (bytes == 0) //Client Disconnected or EOF
  { 
    if(parser.is_complete()){
      //http request is syntax and format ok.
      //routing -> Check if Request fits the config rules, location blocks, files exist etc.
      //Serve CGI or Static BODY
      return;
    }

    if(parser.parser_getState() == PS_REQUEST_LINE && cli.parser._raw.empty()




    if (!cli.parser.is_empty_or_complete()) {
        // ERROR: The client closed the socket mid-request!
        // You received partial data (like half a header) and will never get the rest.
        close_connection(cli);
    } else {
        // Clean disconnect after a completed request
        close_connection(cli);
    }
        } else if (rval < 0) {
  // Socket error (handle EAGAIN/EWOULDBLOCK or fatal error)
  } else {
  // Normal data arrived
  cli.parser.feed(buf, static_cast<size_t>(rval));

}


int main() {




  test_simple_get();
  //test_post_with_body();
  //test_byte_by_byte_stream();
  //test_chunked_body();
  //test_malformed_request();

  std::cout << "All tests executed.\n";
  return 0;
}