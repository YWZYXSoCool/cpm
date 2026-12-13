# CPM

A hobbyist package manager for C — ready to use out of the box and extensible.

## Features

- [x] Dependency system
- [x] Meta-building
- [x] Debug/Release division
- [x] Building itself
- [ ] Extension system
- [ ] Cross-platform reliability

And more...

## Build

### Windows

In the root of the cpm project, firstly run:

```bash
./fixed/cpm.exe install
```

Then run:

```bash
./fixed/cpm.exe build
```

or you can use your toolchain like clang:

```bash
clang -std=c23 -Wall -Wextra -DCJSON_HIDE_SYMBOLS \
    -Isrc -Ivendor/argparse -Ivendor/cJSON \
    src/*/*.c vendor/argparse/argparse.c vendor/cJSON/cJSON.c \
    -o cpm.exe
```

Then check the build/debug.

### Linux/MacOs and so on

To be continued...

## Quick Start

### `new` command

Not available yet.

### Manual

Create a structure as follows:

```
- root
|  - cpm.json
|  - main.c
```

Write:

```json
{
  "name": "hello-world",
  "version": "0.0.1",
  "build": {
    "cc": "clang",
    "sources": ["main.c"]
  }
}
```

into the `cpm.json`.

Write:

```c
#include <stdio.h>

int main() {
    printf("Hello world!");
    return 0;
}
```

into the `main.c`.

Then run:

```bash
cpm run
```

It will outputs: `Hello world!`.

## Commands

| Command     | Description                                                        |
| ----------- | ------------------------------------------------------------------ |
| build       | Build a cpm project into the `build` dir                           |
| clean       | Clean the `build` dir                                              |
| run         | Build and run the executable file                                  |
| fmt         | Format or check the project                                        |
| add         | Add a dependency into `cpm.json`                                   |
| remove      | Remove a dependency from `cpm.json`                                |
| install / i | Install a dependency in `cpm.json` if it isn't in the `vendor` dir |
| uninstall   | Uninstall a dependency in `cpm.json`                               |

## Dependencies

- [Argparse](https://github.com/cofyc/argparse)
- [cJSON](https://github.com/DaveGamble/cJSON)

## License

Licensed under the MIT License. See [LICENSE](LICENSE).
