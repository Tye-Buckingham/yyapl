#ifndef COPY_H
#define COPY_H

struct call;
struct arg;
struct id_list;

struct call* Copy(struct arg* al);
void copy_add_tac(struct call* c, struct id_list* ids);

#endif /* COPY_H */
