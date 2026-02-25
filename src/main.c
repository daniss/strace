#include "ft_strace.h"

#include <errno.h>
#include <stdio.h>
#include <string.h>

static int parse_args(int argc, char **argv, t_trace_opts *opts)
{
	int index;

	index = 1;
	opts->summary_only = 0;
	if (index < argc && strcmp(argv[index], "-c") == 0)
	{
		opts->summary_only = 1;
		index++;
	}
	if (index >= argc)
		return -1;
	opts->cmd_argv = &argv[index];
	return 0;
}

int main(int argc, char **argv, char **envp)
{
	t_trace_opts opts;

	if (parse_args(argc, argv, &opts) != 0)
	{
		fprintf(stderr, "Usage: %s [-c] command [args ...]\n", argv[0]);
		return 1;
	}
	if (run_trace(&opts, envp) != 0)
		return 1;
	return 0;
}
