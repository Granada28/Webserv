#include "HttpParser.hpp"

void handleClientRead(Client& cli);



void HttpParser::process() 
{
  while (true) {
    switch (_state) {
    case PS_REQUEST_LINE:
    {
      if (!parse_request_line()) //Searches for the first \r\n
        return; //error or not enough bytes have arrived yet, wait for new epolltrigger to call recv again
      else
      {
        _state = PS_HEADERS; //can proceed
        break;
      }
    }
    case PS_HEADERS:
    {
      if (!parse_headers()) //Searches for \r\n\r\n
        return; // error or not enough bytes have arrived yet,
      break; // _state either content length or chunked now
    }
    case PS_BODY_CONTENT_LENGTH:
      if (!parse_body_content_length())
        return;
      break; //_state should be COMPLETE
    case PS_BODY_CHUNKED:
      if (!parse_body_chunked())
        return;
      break; //_state should be COMPLETE
    case PS_COMPLETE:
    case PS_ERROR: //should be covered already by returning false from previous functionss
    case ERR_BAD_REQUEST:
    case ERR_NOT_IMPLEMENTED:
      return;
    }
  }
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