#define _CRT_SECURE_NO_WARNINGS

#include <stdlib.h>

#include "config/project.h"
#include "error.h"
#include "json.h"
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

CtuffErr project_load(const char *path, Project *out) {
    if (!path || !out)
        return ctuff_err_set(CTUFF_ERR_INVALID_ARG);

    char *content = read_file(path);
    if (!content)
        return ctuff_err_fmt(CTUFF_ERR_CONFIG_OPEN, "Cannot open '%s'", path);

    AUTO(cJSON) cJSON *config = cJSON_Parse(content);
    free(content);
    if (!config)
        return ctuff_err_fmt(CTUFF_ERR_CONFIG_PARSE, "Cannot parse '%s'", path);

    AUTO(Project) Project project = {0};

    const char *name;
    if (!get_str_prop(config, "name", &name))
        return ctuff_err_fmt(CTUFF_ERR_CONFIG_MISSING_FIELD,
                             "Missing 'name' in '%s'", path);
    project.name = str_dup(name);
    if (!project.name)
        return ctuff_err_set(CTUFF_ERR_NOMEM);

    const char *version;
    if (!get_str_prop(config, "version", &version))
        return ctuff_err_fmt(CTUFF_ERR_CONFIG_MISSING_FIELD,
                             "Missing 'version' in '%s'", path);
    project.version = str_dup(version);
    if (!project.version)
        return ctuff_err_set(CTUFF_ERR_NOMEM);

    cJSON *build = cJSON_GetObjectItem(config, "build");
    if (!cJSON_IsObject(build))
        return ctuff_err_fmt(CTUFF_ERR_CONFIG_MISSING_FIELD,
                             "Missing 'build' section in '%s'", path);
    if (build_config_from_json(build, &project.build) != 0)
        return g_last_err;

    *out = project;
    project = (Project){0};
    return ctuff_err_set(CTUFF_OK);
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
