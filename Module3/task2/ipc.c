#include "ipc.h"
#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

bool queue_unavailable(int error)
{
    return error == EIDRM || error == EINVAL;
}

bool valid_topic(const char *topic)
{
    size_t length = strlen(topic);
    return length > 0 && length <= TOPIC_MAX && strpbrk(topic, ",\r\n") == NULL;
}

void make_request(Message *message, const char *command, pid_t pid, const char *topic, const char *payload)
{
    message->mtype = BROKER_TYPE;
    if (payload != NULL) {
        snprintf(message->text, sizeof message->text, "%s,%d,%s\n%s", command, pid, topic, payload);
    } else {
        snprintf(message->text, sizeof message->text, "%s,%d,%s", command, pid, topic);
    }
}

bool parse_request(char *text, Request *request)
{
    char *pid_text = strchr(text, ',');
    if (pid_text == NULL)
        return false;
    *pid_text++ = '\0';

    char *topic = strchr(pid_text, ',');
    if (topic == NULL)
        return false;
    *topic++ = '\0';

    char *end;
    errno = 0;
    long pid = strtol(pid_text, &end, 10);
    if (errno != 0 || *end != '\0' || pid <= BROKER_TYPE || pid > INT_MAX) return false;

    char *payload = strchr(topic, '\n');
    if (payload != NULL)
        *payload++ = '\0';
    if (!valid_topic(topic))
        return false;

    *request = (Request){text, (pid_t)pid, topic, payload};
    return true;
}