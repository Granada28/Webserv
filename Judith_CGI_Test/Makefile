# ##### TEST MAKEFILE
NAME = a.out
CXX = c++
CXXFLAGS = -Wall -Wextra -Werror -std=c++98 -Iinclude -g
RM = rm -rf
MAKEFLAGS += --silent

SRC = test_main.cpp \
		test_for_testing.cpp \
      test_public_functions.cpp \
      test_child_helper.cpp \
	  test_read_write.cpp \

# Replaces .cpp with obj/*.o
OBJ = $(addprefix obj/, $(SRC:.cpp=.o))

all: $(NAME)

$(NAME): $(OBJ)
	@$(CXX) $(CXXFLAGS) $(OBJ) -o $(NAME)

obj/%.o: %.cpp
	@mkdir -p obj
	@$(CXX) $(CXXFLAGS) -c $< -o $@

clean:
	@$(RM) obj

fclean: clean
	@$(RM) $(NAME)

re: fclean all  

.PHONY: all clean fclean re