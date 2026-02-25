#ifndef FT_STRACE_H
#define FT_STRACE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <sys/types.h>
#include <time.h>

typedef enum e_abi
{
	ABI_UNKNOWN = 0,
	ABI_64,
	ABI_32
} t_abi;

typedef struct s_trace_opts
{
	int summary_only;
	char **cmd_argv;
} t_trace_opts;

typedef struct s_syscall_info
{
	long nr;
	const char *name;
} t_syscall_info;

typedef struct s_syscall_stat
{
	t_abi abi;
	long nr;
	const char *name;
	unsigned long long calls;
	unsigned long long errors;
	double total_sec;
} t_syscall_stat;

typedef struct s_trace_state
{
	pid_t pid;
	int in_syscall;
	t_abi abi;
	long current_nr;
	unsigned long current_args[6];
	struct timespec enter_ts;
	t_syscall_stat *stats;
	size_t stats_len;
	size_t stats_cap;
	int summary_only;
} t_trace_state;

int run_trace(const t_trace_opts *opts, char *const envp[]);
char *resolve_executable(const char *cmd, char *const envp[]);
const char *syscall_name(t_abi abi, long nr);
void stats_record(t_trace_state *state, t_abi abi, long nr, double elapsed_sec, int is_error);
void stats_print(const t_trace_state *state, double total_sec);

#endif
