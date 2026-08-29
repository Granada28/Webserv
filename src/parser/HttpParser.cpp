
#include "HttpParser.hpp"

// ────────────────────────────────────────────────────────────────────────
//  URI-Hilfsfunktionen (file-local)
// ────────────────────────────────────────────────────────────────────────

/*
** Hilfsfunktion: wandelt einen Hex-Charakter in seinen int-Wert um.
** Wird für Percent-Decoding gebraucht (%2F → '/')
*/
static int hex_val(char c) 
{
  if (c >= '0' && c <= '9')
    return c - '0';
  if (c >= 'a' && c <= 'f')
    return c - 'a' + 10;
  if (c >= 'A' && c <= 'F')
    return c - 'A' + 10;
  return -1;
}

/*
** Percent-Decoding: wandelt URL-kodierte Zeichen zurück.
**   "%20" → " ",  "%2F" → "/",  "+" → " "
*/
static std::string percent_decode(const std::string &s) 
{
  std::string result;
  result.reserve(s.size());
  for (size_t i = 0; i < s.size(); ++i) {
    if (s[i] == '%' && i + 2 < s.size()) {
      int hi = hex_val(s[i + 1]);
      int lo = hex_val(s[i + 2]);
      if (hi >= 0 && lo >= 0) {
        result += static_cast<char>(hi * 16 + lo);
        i += 2;
        continue;
      }
    } else if (s[i] == '+') {
      result += ' '; // In Query-Strings bedeutet '+' ein Leerzeichen
      continue;
    }
    result += s[i];
  }
  return result;
}

/*
** Parst den Query-String in eine Key→Value-Map.
**   "q=hello&page=2&flag" → { "q":"hello", "page":"2", "flag":"" }
*/
static void parse_query_string(const std::string &raw, std::map<std::string, std::string> &out) 
{
  std::istringstream ss(raw);
  std::string token;
  while (std::getline(ss, token, '&')) {
    if (token.empty())
      continue;
    size_t eq = token.find('=');
    if (eq == std::string::npos) {
      out[percent_decode(token)] = ""; // Flag ohne Wert
    } else {
      std::string key = percent_decode(token.substr(0, eq));
      std::string val = percent_decode(token.substr(eq + 1));
      out[key] = val;
    }
  }
}

/*
** Zerlegt einen URI-String in Pfad und Query-String.
**   "/search?q=hello" → path="/search", raw_query="q=hello"
*/
static Uri parse_uri(const std::string &raw_uri) 
{
  Uri uri;
  size_t qmark = raw_uri.find('?');
  if (qmark == std::string::npos) {
    uri.path = percent_decode(raw_uri);
  } else {
    uri.path = percent_decode(raw_uri.substr(0, qmark));
    uri.raw_query = raw_uri.substr(qmark + 1);
    parse_query_string(uri.raw_query, uri.query);
  }
  // Fragment (#...) wird vom Browser nie gesendet → ignorieren
  return uri;
}

// ────────────────────────────────────────────────────────────────────────
//  String-Hilfsfunktionen (file-local)
// ────────────────────────────────────────────────────────────────────────

// Konvertiert einen String in Kleinbuchstaben (für case-insensitive Header-Keys)
static std::string to_lower(std::string s) 
{
  std::transform(s.begin(), s.end(), s.begin(), ::tolower);
  return s;
}

// Entfernt führende und nachfolgende Whitespace-Zeichen
static std::string trim(const std::string &s) 
{
  size_t start = s.find_first_not_of(" \t\r\n");
  if (start == std::string::npos)
    return "";
  size_t end = s.find_last_not_of(" \t\r\n");
  return s.substr(start, end - start + 1);
}

// ════════════════════════════════════════════════════════════════════════
//
//   HttpParser — Implementierung
//
// ════════════════════════════════════════════════════════════════════════

HttpParser::HttpParser() : state_(PS_REQUEST_LINE), error_(ERR_NONE), bytes_remaining_(0) {}


HttpParser::HttpParser(const HttpParser &src) : state_(src.state_), error_(src.error_), bytes_remaining_(src.bytes_remaining_)
{
  this->raw_ = src.raw_;
  this->req_ = src.req_;
}

HttpParser &HttpParser::operator=(const HttpParser &src)
{
  if (this == &src)
    return *this;
  this->state_ = src.state_;
  this->error_ = src.error_;
  this->raw_ = src.raw_;
  this->req_ = src.req_;
  this->bytes_remaining_ = src.bytes_remaining_;
  return *this;
}

HttpParser::~HttpParser(){};

bool HttpParser::is_complete() const 
{ 
  return state_ == PS_COMPLETE; 
}

bool HttpParser::has_error() const 
{ 
  return state_ == PS_ERROR; 
}

void HttpParser::feed(const char *data, size_t len) 
{
  if (state_ == PS_COMPLETE || state_ == PS_ERROR)
    return;
  raw_.append(data, len);
  process();
}

int HttpParser::error_code() const 
{ 
    return static_cast<int>(error_); 
}

const HttpRequest &HttpParser::request() const 
{ 
    return req_; 
}

// ── Haupt-Verarbeitungsschleife ──────────────────────────────────────────
/*
** Wird jedes Mal aufgerufen, wenn neue Bytes angekommen sind.
** Die while(true)-Schleife läuft die State-Machine durch, bis
** entweder der Request vollständig ist, ein Fehler auftritt,
** oder noch mehr Daten nötig sind (break).
*/
void HttpParser::process() 
{
  while (true) {
    switch (state_) {
    case PS_REQUEST_LINE:
      if (!parse_request_line())
        return;
      break;
    case PS_HEADERS:
      if (!parse_headers())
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

// ── State: REQUEST_LINE ──────────────────────────────────────────────────
/*
** Liest die erste Zeile: "METHOD URI HTTP/VERSION\r\n"
** Validiert Methode und HTTP-Version.
** Zerlegt den URI in Pfad + Query-String.
*/
bool HttpParser::parse_request_line() 
{
  size_t crlf = raw_.find("\r\n");
  if (crlf == std::string::npos) 
  {
    // Noch nicht vollständig → mehr Daten abwarten
    if (raw_.size() > MAX_HEADER_SIZE)
      return set_error(ERR_BAD_REQUEST); // Zeile zu lang
    return false;
  }

  std::string line = raw_.substr(0, crlf);
  raw_.erase(0, crlf + 2); // verarbeitete Bytes aus dem Puffer entfernen

  std::istringstream ss(line);
  std::string method, raw_uri, version;
  if (!(ss >> method >> raw_uri >> version))
    return set_error(ERR_BAD_REQUEST); // zu wenig Felder

  // Methoden-Validierung: nur bekannte Methoden akzeptieren
  if (method != "GET" && method != "POST" && method != "DELETE" &&
      method != "PUT" && method != "HEAD" && method != "OPTIONS" &&
      method != "PATCH")
    return set_error(ERR_NOT_IMPLEMENTED);

  // HTTP-Version prüfen: wir unterstützen nur HTTP/1.0 und HTTP/1.1
  if (version != "HTTP/1.1" && version != "HTTP/1.0")
    return set_error(ERR_NOT_IMPLEMENTED);

  // URI darf nicht leer sein und muss mit '/' beginnen
  if (raw_uri.empty() || raw_uri[0] != '/')
    return set_error(ERR_BAD_REQUEST);

  req_.method = method;
  req_.uri = parse_uri(raw_uri);
  req_.version = version;

  state_ = PS_HEADERS;
  return true; // weiter zur nächsten State
}

// ── State: HEADERS ───────────────────────────────────────────────────────
/*
** Liest Header-Zeilen, bis "\r\n\r\n" erreicht wird.
**
** Format einer Header-Zeile: "Key: Value\r\n"
**   - Key wird auf Lowercase normalisiert (HTTP-Headers sind case-insensitive)
**   - Value wird getrimmt
**   - Folgezeilen mit führendem Leerzeichen/Tab werden an den Vorgänger
**     angehängt (Header-Folding, RFC 7230 §3.2.6)
**
** Nach den Headern: Content-Length oder Transfer-Encoding auswerten
** um zu wissen, was als nächstes kommt.
*/
bool HttpParser::parse_headers() 
{
  while (true) {
    size_t crlf = raw_.find("\r\n");
    if (crlf == std::string::npos) {
      if (raw_.size() > MAX_HEADER_SIZE)
        return set_error(ERR_BAD_REQUEST);
      return false; // mehr Daten abwarten
    }

    std::string line = raw_.substr(0, crlf);
    raw_.erase(0, crlf + 2);

    // Leerzeile "\r\n" = Ende der Header
    if (line.empty()) {
      // Body bestimmen: Transfer-Encoding hat Vorrang vor Content-Length
      // (RFC 7230 §3.3.3)
      std::map<std::string, std::string>::iterator te =
          req_.headers.find("transfer-encoding");
      std::map<std::string, std::string>::iterator cl =
          req_.headers.find("content-length");

      if (te != req_.headers.end() &&
          te->second.find("chunked") != std::string::npos) {
        state_ = PS_BODY_CHUNKED;
      } else if (cl != req_.headers.end()) {
        req_.content_length =
            static_cast<size_t>(std::atoi(cl->second.c_str()));
        if (req_.content_length > MAX_BODY_SIZE)
          return set_error(ERR_TOO_LARGE);
        if (req_.content_length == 0) {
          state_ = PS_COMPLETE; // kein Body
        } else {
          bytes_remaining_ = req_.content_length;
          state_ = PS_BODY_CONTENT_LENGTH;
        }
      } else {
        state_ = PS_COMPLETE; // kein Body erwartet
      }
      return true; // nächster Schritt
    }

    // Header-Folding: Zeile beginnt mit Leerzeichen/Tab
    // → an den letzten Header anhängen ("obs-fold", RFC 7230)
    if ((line[0] == ' ' || line[0] == '\t') && !req_.headers.empty()) {
      std::map<std::string, std::string>::iterator last = req_.headers.end();
      --last;
      last->second += " " + trim(line);
      continue;
    }

    // Normaler Header: "Key: Value"
    size_t colon = line.find(':');
    if (colon == std::string::npos || colon == 0)
      return set_error(ERR_BAD_REQUEST); // Doppelpunkt fehlt oder Key leer

    std::string key = to_lower(trim(line.substr(0, colon)));
    std::string value = trim(line.substr(colon + 1));

    // Doppelte Header: Werte komma-getrennt zusammenfassen (RFC 7230 §3.2.2)
    std::map<std::string, std::string>::iterator existing =
        req_.headers.find(key);
    if (existing != req_.headers.end())
      existing->second += ", " + value;
    else
      req_.headers[key] = value;
  }
}

// ── State: BODY_CONTENT_LENGTH ───────────────────────────────────────────
/*
** Liest genau content_length Bytes als Body.
** Kann über mehrere recv()-Aufrufe verteilt ankommen.
*/
bool HttpParser::parse_body_content_length() 
{
  if (raw_.size() >= bytes_remaining_) {
    // Alle Body-Bytes sind angekommen
    req_.body = raw_.substr(0, bytes_remaining_);
    raw_.erase(0, bytes_remaining_);
    bytes_remaining_ = 0;
    state_ = PS_COMPLETE;
    return true;
  }
  // Noch nicht genug Daten → warten
  return false;
}

// ── State: BODY_CHUNKED ──────────────────────────────────────────────────
/*
** Chunked Transfer-Encoding (RFC 7230 §4.1):
**
** Ein Chunk besteht aus:
**   <hex-Größe>\r\n
**   <Daten>\r\n
**
** Der letzte Chunk hat Größe 0:
**   0\r\n
**   \r\n
**
** Wir lesen Chunk-für-Chunk und bauen den Body zusammen.
*/
bool HttpParser::parse_body_chunked() 
{
  while (true) {
    // Chunk-Größen-Zeile lesen
    size_t crlf = raw_.find("\r\n");
    if (crlf == std::string::npos)
      return false; // warten

    std::string size_line = raw_.substr(0, crlf);

    // Chunk-Erweiterungen ignorieren (z.B. "a ; name=value")
    size_t semi = size_line.find(';');
    if (semi != std::string::npos)
      size_line = size_line.substr(0, semi);

    // Hex-Größe parsen
    size_t chunk_size = 0;
    std::istringstream hex_ss(trim(size_line));
    if (!(hex_ss >> std::hex >> chunk_size))
      return set_error(ERR_BAD_REQUEST);

    if (req_.body.size() + chunk_size > MAX_BODY_SIZE)
      return set_error(ERR_TOO_LARGE);

    // Letzter Chunk (Größe 0) → Ende des Bodies
    if (chunk_size == 0) {
      raw_.erase(0, crlf + 2); // "0\r\n" entfernen
      // Trailer-Header überspringen bis "\r\n\r\n" oder "\r\n"
      size_t end = raw_.find("\r\n");
      if (end != std::string::npos)
        raw_.erase(0, end + 2);
      state_ = PS_COMPLETE;
      return true;
    }

    // Prüfen ob der gesamte Chunk + "\r\n" schon im Puffer ist
    size_t total_needed = crlf + 2 + chunk_size + 2;
    if (raw_.size() < total_needed)
      return false; // warten

    // Chunk-Daten an Body anhängen
    req_.body += raw_.substr(crlf + 2, chunk_size);
    raw_.erase(0, total_needed); // Chunk komplett entfernen
  }
}

// ── Fehler setzen ────────────────────────────────────────────────────────
bool HttpParser::set_error(ParseError err)
{
  error_ = err;
  state_ = PS_ERROR;
  return false;
}
