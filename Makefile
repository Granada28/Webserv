# **************************************************************************** #
#                                                                              #
#                                                         :::      ::::::::    #
#    Makefile                                           :+:      :+:    :+:    #
#                                                     +:+ +:+         +:+      #
#    By: tanschpe <tanschpe@student.42wolfsburg.    +#+  +:+       +#+         #
#                                                 +#+#+#+#+#+   +#+            #
#    Created: 2026/07/22 12:04:09 by tanschpe          #+#    #+#              #
#    Updated: 2026/07/22 12:18:43 by tanschpe         ###   ########.fr        #
#                                                                              #
# **************************************************************************** #

NAME = webserv
CXX = c++
#INCLUDES = -Iincludes #-Iincludes/Interfaces
CXXFLAGS = -Wall -Wextra -Werror -std=c++98 -Iinclude -g
RM = rm -f
MAKEFLAGS += --silent

SRC = $(wildcard src/*.cpp) \
      $(wildcard src/cgi/*.cpp)

OBJ_DIR = obj
OBJ = $(patsubst src/%.cpp,$(OBJ_DIR)/%.o,$(SRC))

all: $(NAME)

$(NAME): $(OBJ)
	@$(CXX) $(CXXFLAGS) $(OBJ) -o $(NAME)

$(OBJ_DIR)/%.o: src/%.cpp
	@mkdir -p $(dir $@)
	@$(CXX) $(CXXFLAGS) -c $< -o $@

clean:
	@$(RM) $(OBJ)

fclean: clean
	@$(RM) $(NAME)

re: fclean all
