#include "ft_strace.h"

#include <stdio.h>
#include <stdlib.h>

static int stat_cmp_desc(const void *a, const void *b)
{
	const t_syscall_stat *left;
	const t_syscall_stat *right;

	left = (const t_syscall_stat *)a;
	right = (const t_syscall_stat *)b;
	if (left->total_sec < right->total_sec)
		return 1;
	if (left->total_sec > right->total_sec)
		return -1;
	return 0;
}

void stats_record(t_trace_state *state, t_abi abi, long nr, double elapsed_sec, int is_error)
{
	size_t i;
	t_syscall_stat *new_stats;

	i = 0;
	while (i < state->stats_len)
	{
		if (state->stats[i].abi == abi && state->stats[i].nr == nr)
		{
			state->stats[i].calls++;
			state->stats[i].total_sec += elapsed_sec;
			if (is_error)
				state->stats[i].errors++;
			return;
		}
		i++;
	}
	if (state->stats_len == state->stats_cap)
	{
		size_t new_cap = (state->stats_cap == 0) ? 64 : state->stats_cap * 2;
		new_stats = realloc(state->stats, new_cap * sizeof(*new_stats));
		if (!new_stats)
			return;
		state->stats = new_stats;
		state->stats_cap = new_cap;
	}
	state->stats[state->stats_len].abi = abi;
	state->stats[state->stats_len].nr = nr;
	state->stats[state->stats_len].name = syscall_name(abi, nr);
	state->stats[state->stats_len].calls = 1;
	state->stats[state->stats_len].errors = is_error ? 1 : 0;
	state->stats[state->stats_len].total_sec = elapsed_sec;
	state->stats_len++;
}

void stats_print(const t_trace_state *state, double total_sec)
{
	t_syscall_stat *copy;
	size_t i;
	double pct;
	double usecs_per_call;
	unsigned long long total_calls;
	unsigned long long total_errors;

	if (!state->stats || state->stats_len == 0)
		return;
	copy = malloc(state->stats_len * sizeof(*copy));
	if (!copy)
		return;
	for (i = 0; i < state->stats_len; i++)
		copy[i] = state->stats[i];
	qsort(copy, state->stats_len, sizeof(*copy), stat_cmp_desc);
	total_calls = 0;
	total_errors = 0;
	printf("%% time     seconds  usecs/call     calls    errors syscall\n");
	printf("------ ----------- ----------- --------- --------- ----------------\n");
	for (i = 0; i < state->stats_len; i++)
	{
		total_calls += copy[i].calls;
		total_errors += copy[i].errors;
		pct = (total_sec > 0.0) ? (copy[i].total_sec * 100.0 / total_sec) : 0.0;
		usecs_per_call = (copy[i].calls > 0)
			? (copy[i].total_sec * 1000000.0 / (double)copy[i].calls)
			: 0.0;
		printf("%6.2f %11.6f %11.0f %9llu %9llu %s\n",
			pct,
			copy[i].total_sec,
			usecs_per_call,
			copy[i].calls,
			copy[i].errors,
			copy[i].name);
	}
	printf("------ ----------- ----------- --------- --------- ----------------\n");
	printf("%6.2f %11.6f %11s %9llu %9llu total\n",
		100.0,
		total_sec,
		"",
		total_calls,
		total_errors);
	free(copy);
}
