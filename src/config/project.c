#define _CRT_SECURE_NO_WARNINGS

#include <stdlib.h>

#include "cJSON.h"
#include "config/project.h"
#include "log.h"
#include "platform/fs.h"
#include "str.h"

static _Bool get_str_prop(const cJSON *const from, const char *key,
                          const char **out) {
    cJSON *object = cJSON_GetObjectItem(from, key);
    if (!cJSON_IsString(object))
        return 0;

    *out = object->valuestring;
    return 1;
}

int project_load(const char *path, Project *out) {
    char *content = read_file(path);
    if (!content) {
        error("Cannot open '%s'\n", path);
        return -1;
    }

    cJSON *config = cJSON_Parse(content);
    free(content);
    if (!config) {
        error("Cannot parse '%s'\n", path);
        return -1;
    }

    const char *name;
    if (!get_str_prop(config, "name", &name)) {
        error("Cannot get the name of the project\n");
        goto fail;
    }
    out->name = str_dup(name);
    if (!out->name)
        goto fail;

    const char *version;
    if (!get_str_prop(config, "version", &version)) {
        error("Cannot get the version of the project\n");
        goto fail;
    }
    out->version = str_dup(version);
    if (!out->version)
        goto fail;

    cJSON *build = cJSON_GetObjectItem(config, "build");
    if (!cJSON_IsObject(build)) {
        error("Missing 'build' section in '%s'\n", path);
        goto fail;
    }
    if (build_config_from_json(build, &out->build) != 0)
        goto fail;

    cJSON_Delete(config);
    return 0;

fail:
    cJSON_Delete(config);
    return -1;
}

void project_free(Project *project) {
    if (!project)
        return;

    build_config_free(&project->build);
    free(project->name);
    free(project->version);
    project->name = NULL;
    project->version = NULL;
}
