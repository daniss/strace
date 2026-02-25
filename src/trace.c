#define _GNU_SOURCE
#include "ft_strace.h"

#include <elf.h>
#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ptrace.h>
#include <sys/types.h>
#include <sys/uio.h>
#include <sys/user.h>
#include <sys/wait.h>
#include <unistd.h>

typedef struct s_regs32
{
	uint32_t ebx;
	uint32_t ecx;
	uint32_t edx;
	uint32_t esi;
	uint32_t edi;
	uint32_t ebp;
	uint32_t eax;
	uint16_t xds;
	uint16_t __xds_h;
	uint16_t xes;
	uint16_t __xes_h;
	uint16_t xfs;
	uint16_t __xfs_h;
	uint16_t xgs;
	uint16_t __xgs_h;
	uint32_t orig_eax;
	uint32_t eip;
	uint16_t xcs;
	uint16_t __xcs_h;
	uint32_t eflags;
	uint32_t esp;
	uint16_t xss;
	uint16_t __xss_h;
} t_regs32;

typedef struct s_regs_view
{
	t_abi abi;
	long nr;
	long ret;
	unsigned long args[6];
} t_regs_view;

static double ts_diff_sec(const struct timespec *start, const struct timespec *end)
{
	double sec;
	double nsec;

	sec = (double)(end->tv_sec - start->tv_sec);
	nsec = (double)(end->tv_nsec - start->tv_nsec) / 1000000000.0;
	return sec + nsec;
}

static int read_regs(pid_t pid, t_regs_view *view)
{
	union
	{
		struct user_regs_struct r64;
		t_regs32 r32;
	} regs;
	struct iovec iov;

	memset(&regs, 0, sizeof(regs));
	iov.iov_base = &regs;
	iov.iov_len = sizeof(regs);
	if (ptrace(PTRACE_GETREGSET, pid, (void *)NT_PRSTATUS, &iov) == -1)
		return -1;
	if (iov.iov_len <= sizeof(t_regs32))
	{
		view->abi = ABI_32;
		view->nr = regs.r32.orig_eax;
		view->ret = regs.r32.eax;
		view->args[0] = regs.r32.ebx;
		view->args[1] = regs.r32.ecx;
		view->args[2] = regs.r32.edx;
		view->args[3] = regs.r32.esi;
		view->args[4] = regs.r32.edi;
		view->args[5] = regs.r32.ebp;
	}
	else
	{
		view->abi = ABI_64;
		view->nr = regs.r64.orig_rax;
		view->ret = regs.r64.rax;
		view->args[0] = regs.r64.rdi;
		view->args[1] = regs.r64.rsi;
		view->args[2] = regs.r64.rdx;
		view->args[3] = regs.r64.r10;
		view->args[4] = regs.r64.r8;
		view->args[5] = regs.r64.r9;
	}
	return 0;
}

static void print_syscall_line(const t_trace_state *state, long retval)
{
	const char *name;

	name = syscall_name(state->abi, state->current_nr);
	printf("%s(0x%lx, 0x%lx, 0x%lx, 0x%lx, 0x%lx, 0x%lx) = %ld\n",
		name,
		state->current_args[0],
		state->current_args[1],
		state->current_args[2],
		state->current_args[3],
		state->current_args[4],
		state->current_args[5],
		retval);
}

static int child_exec(const t_trace_opts *opts, char *const envp[])
{
	char *exec_path;

	exec_path = resolve_executable(opts->cmd_argv[0], envp);
	if (!exec_path)
	{
		fprintf(stderr, "ft_strace: cannot find '%s': %s\n", opts->cmd_argv[0], strerror(errno));
		return 127;
	}
	raise(SIGSTOP);
	execve(exec_path, opts->cmd_argv, envp);
	fprintf(stderr, "ft_strace: execve failed for '%s': %s\n", exec_path, strerror(errno));
	free(exec_path);
	return 127;
}

static int attach_and_prepare(pid_t child)
{
	int status;
	long opts;

	if (waitpid(child, &status, WUNTRACED) == -1)
		return -1;
	if (WIFEXITED(status) || WIFSIGNALED(status))
		return 1;
	if (!WIFSTOPPED(status))
		return -1;
	if (ptrace(PTRACE_SEIZE, child, 0, 0) == -1)
		return -1;
	opts = PTRACE_O_TRACESYSGOOD | PTRACE_O_EXITKILL;
	if (ptrace(PTRACE_SETOPTIONS, child, 0, (void *)opts) == -1)
		return -1;
	if (ptrace(PTRACE_LISTEN, child, 0, 0) == -1)
		return -1;
	if (kill(child, SIGCONT) == -1)
		return -1;
	if (waitpid(child, &status, 0) == -1)
		return -1;
	if (!WIFSTOPPED(status))
		return -1;
	if (ptrace(PTRACE_SYSCALL, child, 0, 0) == -1)
		return -1;
	return 0;
}

static void print_signal_stop(pid_t pid)
{
	siginfo_t siginfo;

	memset(&siginfo, 0, sizeof(siginfo));
	if (ptrace(PTRACE_GETSIGINFO, pid, 0, &siginfo) == -1)
		return;
	fprintf(stderr, "--- signal %d (%s), code=%d ---\n",
		siginfo.si_signo,
		strsignal(siginfo.si_signo),
		siginfo.si_code);
}

static int trace_loop(t_trace_state *state, double *total_sec)
{
	int status;
	int sig_to_deliver;
	t_regs_view regs;
	struct timespec now;
	double elapsed;

	while (1)
	{
		if (waitpid(state->pid, &status, 0) == -1)
			return -1;
		if (WIFEXITED(status))
			return WEXITSTATUS(status);
		if (WIFSIGNALED(status))
		{
			fprintf(stderr, "+++ killed by signal %d (%s) +++\n", WTERMSIG(status), strsignal(WTERMSIG(status)));
			return 128 + WTERMSIG(status);
		}
		sig_to_deliver = 0;
		if (WIFSTOPPED(status))
		{
			int stop_sig = WSTOPSIG(status);
			if (stop_sig == (SIGTRAP | 0x80))
			{
				if (read_regs(state->pid, &regs) == -1)
					return -1;
				if (!state->in_syscall)
				{
					state->abi = regs.abi;
					state->current_nr = regs.nr;
					for (int i = 0; i < 6; i++)
						state->current_args[i] = regs.args[i];
					clock_gettime(CLOCK_MONOTONIC, &state->enter_ts);
					state->in_syscall = 1;
				}
				else
				{
					clock_gettime(CLOCK_MONOTONIC, &now);
					elapsed = ts_diff_sec(&state->enter_ts, &now);
					*total_sec += elapsed;
					stats_record(state, state->abi, state->current_nr, elapsed, regs.ret < 0);
					if (!state->summary_only)
						print_syscall_line(state, regs.ret);
					state->in_syscall = 0;
				}
			}
			else if (stop_sig == SIGTRAP)
			{
				sig_to_deliver = 0;
			}
			else
			{
				if (stop_sig != SIGCONT)
					print_signal_stop(state->pid);
				sig_to_deliver = stop_sig;
			}
		}
		if (ptrace(PTRACE_SYSCALL, state->pid, 0, (void *)(long)sig_to_deliver) == -1)
			return -1;
	}
}

int run_trace(const t_trace_opts *opts, char *const envp[])
{
	t_trace_state state;
	pid_t child;
	int rc;
	double total_sec;

	memset(&state, 0, sizeof(state));
	state.summary_only = opts->summary_only;
	child = fork();
	if (child == -1)
	{
		perror("fork");
		return -1;
	}
	if (child == 0)
		exit(child_exec(opts, envp));
	state.pid = child;
	rc = attach_and_prepare(child);
	if (rc == 1)
		return 1;
	if (rc == -1)
	{
		perror("ptrace/attach");
		kill(child, SIGKILL);
		waitpid(child, NULL, 0);
		return -1;
	}
	total_sec = 0.0;
	rc = trace_loop(&state, &total_sec);
	if (opts->summary_only)
		stats_print(&state, total_sec);
	free(state.stats);
	if (rc < 0)
		perror("trace_loop");
	return (rc < 0) ? -1 : 0;
}
