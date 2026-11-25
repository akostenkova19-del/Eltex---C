#ifndef ROLES_H
#define ROLES_H

int run_broker(void);
int run_publisher(const char *topic);
int run_subscriber(int topic_count, char *topics[]);

#endif
