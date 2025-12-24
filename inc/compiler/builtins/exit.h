#ifndef EXIT_H
#define EXIT_H

struct call;
struct arg;

struct call* Exit(struct arg* al);
void exit_add_tac(struct call* e);

#endif /* EXIT_H */
