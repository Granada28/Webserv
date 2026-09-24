NAME        = webserv

CXX         = c++
CXXFLAGS    = -Wall -Wextra -Werror -std=c++98
INCLUDES    = -I. -Icgi_files

# Source files
SRCS        = config.cpp \
              httpParser.cpp \
              client.cpp \
              main.cpp \
              important.cpp \
              cgi_files/cgi_output_parsing.cpp \
              cgi_files/cgi_execCGI.cpp \
              cgi_files/resetCGI.cpp \
			  cgi_files/cgi_for_testing.cpp

# Object files placed inside an obj/ directory
OBJ_DIR     = obj
OBJS        = $(SRCS:%.cpp=$(OBJ_DIR)/%.o)

# Colors for terminal output
GREEN       = \033[0;32m
YELLOW      = \033[0;33m
RESET       = \033[0m

all: $(NAME)

$(NAME): $(OBJS)
	@$(CXX) $(CXXFLAGS) $(OBJS) -o $(NAME)
	@echo "$(GREEN)$(NAME) successfully built!$(RESET)"

# Pattern rule for compiling .cpp to .o inside OBJ_DIR
$(OBJ_DIR)/%.o: %.cpp
	@mkdir -p $(dir $@)
	@echo "$(YELLOW)Compiling: $<$(RESET)"
	@$(CXX) $(CXXFLAGS) $(INCLUDES) -c $< -o $@

clean:
	@rm -rf $(OBJ_DIR)
	@echo "$(YELLOW)Object files removed.$(RESET)"

fclean: clean
	@rm -f $(NAME)
	@echo "$(YELLOW)Binary $(NAME) removed.$(RESET)"

re: fclean all

.PHONY: all clean fclean re