FLAGS = -Wall -Wextra -Werror -std=c++98
SRCS = main.cpp IrcServer.cpp Network.cpp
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

run: FLAGS += -fsanitize=address	
run: $(NAME)
	./$(NAME) 4242 supersecurepassword

.PHONY: all clean fclean re run
