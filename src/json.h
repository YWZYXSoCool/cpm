#ifndef CTUFF_JSON_H
#define CTUFF_JSON_H

#include "cJSON.h"
#include "cleanup.h"

DEFINE_CLEANUP(cJSON) {
    cJSON_Delete(*(cJSON **)ptr);
}

#endif
