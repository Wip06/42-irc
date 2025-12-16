SRCS = main.cpp network.cpp irc_server.cpp client_data.cpp parsing.cpp

ifdef MAKEDIR:
!ifdef MAKEDIR

# ========= MAKEFILE FOR WINDOWS ========= #

FLAGS = /W3 /WX /std:c++14 /EHsc
OBJS = $(SRCS:.cpp=.obj)
NAME = ircserv.exe

all: $(NAME)

.cpp.obj:
	cl $(FLAGS) /c $<

$(NAME): $(OBJS)
	cl $(FLAGS) $(OBJS) /Fe$(NAME)

clean:
	del $(OBJS) 2>NUL || echo No objects.

fclean: clean
	del $(NAME) 2>NUL || echo No exe.

re: fclean all

run: re
	$(NAME) 6969 ok

.PHONY: all clean fclean re run

# ======================================== #

!else
else

# ========= MAKEFILE FOR UNIX ========= #

FLAGS = -Wall -Wextra -Werror -std=c++98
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

# ===================================== #

endif
!endif :
