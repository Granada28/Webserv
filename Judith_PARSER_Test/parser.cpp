#include "parser.hpp"


bool HttpParser::is_idle() const {      //Hanging on state Request line with no bytes in parser buffer _raw
  return _state == PS_REQUEST_LINE && _raw.empty();
}

bool HttpParser::is_incomplete() const {
  return !is_idle();
}

ParseState HttpParser::state(){
    return _state;
}

bool HttpParser::has_error() const 
{ 
  return _state == PS_ERROR; 
}

