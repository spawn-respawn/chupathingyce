#ifndef CHUPA_JSON_LOOKUP_H
#define CHUPA_JSON_LOOKUP_H
#include "../../port/linux/src/json_reader.h"
#include <stdbool.h>

/* Return a bounded cursor, rejecting duplicate definitions of the requested key. */
static inline bool chupa_json_member(struct json object, const char *key, struct json *out)
{
    char name[2048];
    bool found = false;
    if (!take(&object, '{') || take(&object, '}')) return false;
    do {
        if (!json_string(&object, name, sizeof(name)) || !take(&object, ':')) return false;
        const char *start = object.at;
        if (!json_skip(&object, 1)) return false;
        if (!strcmp(key, name)) {
            if (found) return false;
            *out = (struct json){start, object.at};
            found = true;
        }
    } while (take(&object, ','));
    return found && take(&object, '}');
}

#endif
