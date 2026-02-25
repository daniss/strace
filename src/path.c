#include "ft_strace.h"

#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static char *xstrdup(const char *src)
{
	size_t len;
	char *dst;

	len = strlen(src);
	dst = (char *)malloc(len + 1);
	if (!dst)
		return NULL;
	memcpy(dst, src, len + 1);
	return dst;
}

static const char *find_env_value(char *const envp[], const char *key)
{
	size_t key_len;
	size_t i;

	key_len = strlen(key);
	i = 0;
	while (envp && envp[i])
	{
		if (strncmp(envp[i], key, key_len) == 0 && envp[i][key_len] == '=')
			return envp[i] + key_len + 1;
		i++;
	}
	return NULL;
}

static char *join_path_cmd(const char *dir, const char *cmd)
{
	size_t dir_len;
	size_t cmd_len;
	char *full;

	dir_len = strlen(dir);
	cmd_len = strlen(cmd);
	full = (char *)malloc(dir_len + 1 + cmd_len + 1);
	if (!full)
		return NULL;
	memcpy(full, dir, dir_len);
	full[dir_len] = '/';
	memcpy(full + dir_len + 1, cmd, cmd_len + 1);
	return full;
}

char *resolve_executable(const char *cmd, char *const envp[])
{
	const char *path;
	char *path_copy;
	char *saveptr;
	char *dir;

	if (!cmd || *cmd == '\0')
		return NULL;
	if (strchr(cmd, '/'))
		return xstrdup(cmd);
	path = find_env_value(envp, "PATH");
	if (!path)
		path = "/usr/local/sbin:/usr/local/bin:/usr/sbin:/usr/bin:/sbin:/bin";
	path_copy = xstrdup(path);
	if (!path_copy)
		return NULL;
	saveptr = path_copy;
	while (*saveptr)
	{
		char *next_colon;
		char *candidate;

		next_colon = strchr(saveptr, ':');
		if (next_colon)
			*next_colon = '\0';
		dir = saveptr;
		if (*dir == '\0')
			dir = ".";
		candidate = join_path_cmd(dir, cmd);
		if (candidate && access(candidate, X_OK) == 0)
		{
			free(path_copy);
			return candidate;
		}
		free(candidate);
		if (!next_colon)
			break;
		saveptr = next_colon + 1;
	}
	free(path_copy);
	errno = ENOENT;
	return NULL;
}
