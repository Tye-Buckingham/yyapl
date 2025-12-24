#ifndef ASYNC_H
#define ASYNC_H

struct call;
struct arg;

struct call* Async(struct call* call);
void async_add_tac(struct call* async);

#endif /* ASYNC_H */
