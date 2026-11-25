#include "queues.h"
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

#define QUEUE_CAPACITY 5
#define OPEN_ATTEMPTS 3

int open_chat_queues(ChatQueues *queues, const char *name)
{
    if (*name == '/')
        ++name;

    if (*name == '\0') {
        errno = EINVAL;
        return -1;
    }

    int length = snprintf(queues->first_name, sizeof queues->first_name, "/%s_1", name);
    if (length < 0 || (size_t)length >= sizeof queues->first_name) {
        errno = ENAMETOOLONG;
        return -1;
    }

    snprintf(queues->second_name, sizeof queues->second_name, "/%s_2", name);

    struct mq_attr attributes = {
        .mq_maxmsg = QUEUE_CAPACITY,
        .mq_msgsize = MESSAGE_SIZE
    };

    queues->incoming = mq_open(queues->first_name, O_CREAT | O_EXCL | O_RDONLY | O_NONBLOCK, 0600, &attributes);
    if (queues->incoming != (mqd_t)-1) {
        queues->creator = true;
        queues->outgoing = mq_open(queues->second_name, O_CREAT | O_EXCL | O_WRONLY | O_NONBLOCK, 0600, &attributes);
        if (queues->outgoing != (mqd_t)-1)
            return 0;

        int error = errno;
        mq_close(queues->incoming);
        mq_unlink(queues->first_name);
        errno = error;
        return -1;
    }

    if (errno != EEXIST)
        return -1;

    queues->creator = false;
    queues->outgoing = mq_open(queues->first_name, O_WRONLY | O_NONBLOCK);
    if (queues->outgoing == (mqd_t)-1)
        return -1;

    for (int attempt = 1; attempt <= OPEN_ATTEMPTS; ++attempt) {
        queues->incoming = mq_open(queues->second_name, O_RDONLY | O_NONBLOCK);
        if (queues->incoming != (mqd_t)-1)
            return 0;
        if (errno != ENOENT || attempt == OPEN_ATTEMPTS)
            break;

        sleep(1);
    }

    int error = errno;
    mq_close(queues->outgoing);
    errno = error;
    return -1;
}

int close_chat_queues(const ChatQueues *queues)
{
    mq_close(queues->incoming);
    mq_close(queues->outgoing);

    if (!queues->creator)
        return 0;

    int error = 0;

    if (mq_unlink(queues->second_name) == -1)
        error = errno;

    int result = mq_unlink(queues->first_name);

    if (error != 0) {
        errno = error;
        return -1;
    }

    return result;
}
