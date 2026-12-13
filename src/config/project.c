#define _CRT_SECURE_NO_WARNINGS

#include <stdio.h>
#include <stdlib.h>

#include "cJSON.h"
#include "common/log.h"
#include "common/str.h"
#include "config/project.h"
#include "platform/fs.h"

static _Bool get_str_prop(const cJSON *const from, const char *key,
                          const char **out) {
    cJSON *object = cJSON_GetObjectItem(from, key);
    if (!cJSON_IsString(object))
        return 0;

    *out = object->valuestring;
    return 1;
}

Project *project_load(const char *path) {
    char *content = read_file(path);
    if (!content) {
        error("Cannot open '%s'\n", path);
        return NULL;
    }

    cJSON *config = cJSON_Parse(content);
    free(content);
    if (!config) {
        error("Cannot parse '%s'\n", path);
        return NULL;
    }

    Project *project = calloc(1, sizeof(*project));
    if (!project) {
        cJSON_Delete(config);
        return NULL;
    }

    const char *name;
    if (!get_str_prop(config, "name", &name)) {
        error("Cannot get the name of the project\n");
        goto fail;
    }
    project->name = str_dup(name);
    if (!project->name)
        goto fail;

    const char *version;
    if (!get_str_prop(config, "version", &version)) {
        error("Cannot get the version of the project\n");
        goto fail;
    }
    project->version = str_dup(version);
    if (!project->version)
        goto fail;

    cJSON *build = cJSON_GetObjectItem(config, "build");
    if (!cJSON_IsObject(build)) {
        error("Missing 'build' section in '%s'\n", path);
        goto fail;
    }
    if (build_config_from_json(build, &project->build) != 0)
        goto fail;

    cJSON_Delete(config);
    return project;

fail:
    project_free(project);
    cJSON_Delete(config);
    return NULL;
}

void project_free(Project *project) {
    if (!project)
        return;

    build_config_free(&project->build);
    free(project->name);
    free(project->version);
    free(project);
}
