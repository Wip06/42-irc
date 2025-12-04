# Detect OS
UNAME_S := $(shell uname -s)
ifeq ($(UNAME_S), Darwin)
    OS_SRCS = NetworkApple.cpp
else
    OS_SRCS = NetworkLinux.cpp
endif

FLAGS = -Wall -Wextra -Werror -std=c++98
SRCS = main.cpp Network.cpp IrcServer.cpp ClientData.cpp $(OS_SRCS)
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
run: $(NAME)
	./$(NAME) 6969 supersecurepassword

.PHONY: all clean fclean re run
