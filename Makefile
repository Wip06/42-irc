# Detect OS
UNAME_S := $(shell uname -s)
ifeq ($(UNAME_S), Darwin)
    OS_SRCS = network_apple.cpp
else
    OS_SRCS = network_linux.cpp
endif

FLAGS = -Wall -Wextra -Werror -std=c++98
SRCS = main.cpp network.cpp irc_server.cpp client_data.cpp parsing.cpp $(OS_SRCS)
OBJS = $(SRCS:.cpp=.o)
NAME = ircserv

all: $(NAME)

%.o: %.cpp
	c++ $(FLAGS) -c $< -o $@

$(NAME): $(OBJS)
	c++ $(FLAGS) $(OBJS) -o $(NAME)

clean:
	rm -f $(OBJS)

fclean:
	rm -f $(OBJS) $(NAME)

re: fclean all

run: FLAGS += -fsanitize=address -g	
run: re
	./$(NAME) 6969 ok

.PHONY: all clean fclean re run
