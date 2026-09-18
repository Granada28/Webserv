# ##### TEST MAKEFILE
NAME = test_run
CXX = c++


#INCLUDES = -Iincludes #-Iincludes/Interfaces
CXXFLAGS = -Wall -Wextra -Werror -std=c++98 -Iinclude -g
RM = rm -f
MAKEFLAGS += --silent

#SRC = $(wildcard src/*.cpp) \

SRC =	test_main_J.cpp \

OBJ = $(SRC:src/%.cpp=obj/%.o)

all: $(NAME)

$(NAME): $(OBJ)
	@$(CXX) $(CXXFLAGS) $(OBJ) -o $(NAME)

obj/%.o: src/%.cpp
	@mkdir -p obj
	@$(CXX) $(CXXFLAGS) -c $< -o $@

clean:
	@$(RM) $(OBJ)

fclean: clean
	@$(RM) $(NAME)

re: fclean all
