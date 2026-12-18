#define _CRT_SECURE_NO_WARNINGS

#include <stdlib.h>

#include "cJSON.h"
#include "config/project.h"
#include "error.h"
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
    if (!path || !out)
        return ctuff_err_set(CTUFF_ERR_INVALID_ARG);

    char *content = read_file(path);
    if (!content)
        return ctuff_err_fmt(CTUFF_ERR_CONFIG_OPEN, "Cannot open '%s'", path);

    cJSON *config = cJSON_Parse(content);
    free(content);
    if (!config)
        return ctuff_err_fmt(CTUFF_ERR_CONFIG_PARSE, "Cannot parse '%s'", path);

    Project project = {0};

    const char *name;
    if (!get_str_prop(config, "name", &name)) {
        ctuff_err_fmt(CTUFF_ERR_CONFIG_MISSING_FIELD, "Missing 'name' in '%s'",
                      path);
        goto fail;
    }
    project.name = str_dup(name);
    if (!project.name) {
        ctuff_err_set(CTUFF_ERR_NOMEM);
        goto fail;
    }

    const char *version;
    if (!get_str_prop(config, "version", &version)) {
        ctuff_err_fmt(CTUFF_ERR_CONFIG_MISSING_FIELD,
                      "Missing 'version' in '%s'", path);
        goto fail;
    }
    project.version = str_dup(version);
    if (!project.version) {
        ctuff_err_set(CTUFF_ERR_NOMEM);
        goto fail;
    }

    cJSON *build = cJSON_GetObjectItem(config, "build");
    if (!cJSON_IsObject(build)) {
        ctuff_err_fmt(CTUFF_ERR_CONFIG_MISSING_FIELD,
                      "Missing 'build' section in '%s'", path);
        goto fail;
    }
    if (build_config_from_json(build, &project.build) != 0)
        goto fail;

    cJSON_Delete(config);
    *out = project;
    return ctuff_err_set(CTUFF_OK);

fail:
    project_free(&project);
    cJSON_Delete(config);
    return g_last_err;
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
