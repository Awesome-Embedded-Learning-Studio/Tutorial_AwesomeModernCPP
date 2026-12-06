# 卷七实践话题·配置文件处理配套示例

每个目录对应一篇的配套示例，目录名开头的数字对应篇目序号。所有命令都在对应目录里运行。构建产物（`build/` 目录）不要提交。四个目录里的 `greet.yaml` 是同一份文件，第 1 篇从头读到尾，第 2 篇起程序读它、改它、写回它。

| 目录 | 对应篇目 | 内容 |
| --- | --- | --- |
| `01-config-channels/` | 配置文件管什么 | `greet.yaml` 是第 1 篇从头读到尾的那份配置，第 1 篇不需要构建。同目录的 `CMakeLists.txt` 和 `main.cpp` 是问候程序，留着备查 |
| `02-yaml-read/` | 读进来：用 yaml-cpp 读配置 | FetchContent 拉 yaml-cpp 0.9.0，`greet` 读配置取值遍历名单，`yaml_types` 打印各节点的类型 |
| `03-config-to-struct/` | 对上自己的结构体 | `convert<Settings>` 特化加业务校验，六种输入各跑一遍 |
| `04-write-back/` | 写回去 | `encode` 补齐，把改过的问候语写进 `greet.out.yaml`，再用 Emitter 发一遍 |

02 到 04 的构建都一样，进目录跑两条命令：

```sh
cmake -B build -G Ninja
cmake --build build
```

第一次 configure 需要联网，yaml-cpp 的源码从 GitHub 拉取，之后留在 `build/_deps` 里。三个程序都用相对路径找 `greet.yaml`，在示例目录里运行最省事。

## 01-config-channels

第 1 篇只读 `greet.yaml`，不构建。想自己看一遍解析结果，在仓库根目录跑：

```sh
.venv/bin/python -c "import yaml; print(yaml.safe_load(open('code/examples/vol7/practice-config/01-config-channels/greet.yaml', encoding='utf-8')))"
```

## 02-yaml-read

`./build/greet Alice` 打五条问候（Alice 两遍加名单三人），`./build/greet` 打一行用法，`./build/yaml_types` 打类型表。

## 03-config-to-struct

`./build/greet Alice` 按 `greet.yaml` 现状打印。六种输入不用改代码，改 `greet.yaml` 再跑同一条命令，改动与期望输出对照文章第三节的实录。

## 04-write-back

`./build/greet 早上好` 把问候语换成 早上好 写进 `greet.out.yaml`，原 `greet.yaml` 不动。核对用 `cat greet.out.yaml` 和 `head -1 greet.yaml`。
