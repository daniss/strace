NAME := ft_strace
CC := cc
CFLAGS := -Wall -Wextra -Werror -std=c11 -O2
CPPFLAGS := -Iinclude

SRCS := \
	src/main.c \
	src/path.c \
	src/trace.c \
	src/syscall_table.c \
	src/summary.c

OBJS := $(SRCS:.c=.o)

all: $(NAME)

$(NAME): $(OBJS)
	$(CC) $(CFLAGS) $(OBJS) -o $(NAME)

clean:
	rm -f $(OBJS)

fclean: clean
	rm -f $(NAME)

re: fclean all

.PHONY: all clean fclean re
