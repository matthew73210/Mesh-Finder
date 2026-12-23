#include "command.h"

#include <errno.h>
#include <string.h>

#include <zephyr/sys/util.h>

enum command_line_result command_line_feed(struct command_line *line, uint8_t byte)
{
	if (byte == '\r' || byte == '\n') {
		const bool ready = line->used != 0 && !line->discard;

		line->text[line->used] = '\0';
		line->used = 0;
		line->discard = false;
		return ready ? COMMAND_READY : COMMAND_INCOMPLETE;
	}
	if (line->discard) {
		return COMMAND_INCOMPLETE;
	}
	if ((byte != '\t' && (byte < ' ' || byte > '~')) ||
	    line->used == sizeof(line->text) - 1) {
		line->discard = true;
		return COMMAND_DROPPED;
	}
	line->text[line->used++] = (char)byte;
	return COMMAND_INCOMPLETE;
}

char *command_split(char **line)
{
	const char *const space = " \t";
	char *verb = *line + strspn(*line, space);
	char *arg = verb + strcspn(verb, space);

	if (*arg != '\0') {
		*arg++ = '\0';
		arg += strspn(arg, space);
		size_t length = strlen(arg);

		while (length != 0 && (arg[length - 1] == ' ' || arg[length - 1] == '\t')) {
			arg[--length] = '\0';
		}
	}
	*line = verb;
	return arg;
}

int command_find_target(const struct discovery *nodes, const char *argument,
			const struct meshcore_advert **target)
{
	enum { SHORT_KEY_BYTES = 4 };
	const size_t length = strlen(argument);
	const bool all_hex = length == strspn(argument, "0123456789abcdefABCDEF");
	uint8_t key[MESHCORE_KEY_BYTES];
	size_t key_bytes = 0;

	*target = NULL;
	if (all_hex || length == sizeof(key) * 2) {
		if (!all_hex || (length != SHORT_KEY_BYTES * 2 && length != sizeof(key) * 2)) {
			return -EINVAL;
		}
		key_bytes = hex2bin(argument, length, key, sizeof(key));
		if (key_bytes != length / 2) {
			return -EINVAL;
		}
	}
	for (size_t i = 0; i < nodes->count; ++i) {
		const struct meshcore_advert *node = &nodes->recent[i];
		const bool matches = key_bytes ? memcmp(node->key, key, key_bytes) == 0 :
			strcmp(node->name, argument) == 0;

		if (matches) {
			if (*target != NULL) {
				*target = NULL;
				return -EEXIST;
			}
			*target = node;
		}
	}
	return *target != NULL ? 0 : -ENOENT;
}
