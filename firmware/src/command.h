#ifndef MESH_FINDER_COMMAND_H
#define MESH_FINDER_COMMAND_H

#include "discovery.h"

#define CONSOLE_COMMAND_SIZE 96

struct command_line {
	char text[CONSOLE_COMMAND_SIZE];
	size_t used;
	bool discard;
};

enum command_line_result { COMMAND_INCOMPLETE, COMMAND_READY, COMMAND_DROPPED };

enum command_line_result command_line_feed(struct command_line *line, uint8_t byte);
char *command_split(char **line);
int command_find_target(const struct discovery *nodes, const char *argument,
			const struct meshcore_advert **target);

#endif
