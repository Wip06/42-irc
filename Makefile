SRCS = src/main.cpp \
	   src/network/network.cpp src/network/client_data.cpp src/network/parsing.cpp \
	   src/core/irc_server.cpp src/core/irc_utils.cpp \
	   src/commands/auth.cpp src/commands/channel.cpp src/commands/message.cpp

ifdef MAKEDIR:
!ifdef MAKEDIR

# ========= MAKEFILE FOR WINDOWS ========= #

FLAGS = /W3 /WX /std:c++14 /EHsc /I include
OBJS = $(SRCS:.cpp=.obj)
NAME = ircserv.exe

all: $(NAME)

.cpp.obj:
	cl $(FLAGS) /c $< /Fo$@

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

FLAGS = -Wall -Wextra -Werror -std=c++98 -I include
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
