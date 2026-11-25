NAME        = webserv
CXX         = c++
CXXFLAGS    = -Wall -Wextra -Werror -std=c++98 -Iinclude -g
RM          = rm -rf
MAKEFLAGS  += --silent

SRC         = src/Autoindex.cpp \
              src/CgiReadOutput.cpp \
              src/ConfigParser.cpp \
              src/Responder.cpp \
              src/Server.cpp \
              src/cgiHelper.cpp \
              src/cgiOutputParsing.cpp \
              src/cgiStart.cpp \
              src/client.cpp \
              src/handleClientRead.cpp \
              src/httpParser.cpp \
              src/main.cpp
HDR         = include/Autoindex.hpp \
              include/Cgi.hpp \
              include/Client.hpp \
              include/ConfigParser.hpp \
              include/HttpParser.hpp \
              include/Responder.hpp \
              include/Server.hpp \
              include/Webserv.hpp
OBJ_DIR     = obj
OBJ         = $(patsubst src/%.cpp, $(OBJ_DIR)/%.o, $(SRC))

all:
	@if $(MAKE) -q $(NAME); then \
		echo "Nothing to make"; \
	else \
		$(MAKE) $(NAME); \
	fi

$(NAME): $(OBJ)
	@$(CXX) $(CXXFLAGS) $(OBJ) -o $(NAME)

$(OBJ_DIR)/%.o: src/%.cpp $(HDR)
	@mkdir -p $(OBJ_DIR)
	@$(CXX) $(CXXFLAGS) -c $< -o $@

clean:
	@$(RM) $(OBJ_DIR)

fclean: clean
	@$(RM) $(NAME)

re: fclean all

.PHONY: all clean fclean re
