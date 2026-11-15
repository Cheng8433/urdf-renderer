# GLAD（GL 3.3 Core 加载器）

本目录是 glad2 生成的源码，随仓库提交，保证离线、可复现构建（无需 Python / 联网）。

重新生成：

```powershell
pip install glad2
python -m glad --api gl:core=3.3 --out-path third_party/glad --reproducible --quiet c
```

- `--reproducible`：使用 glad2 内置的 Khronos 规范快照，不联网抓取最新规范。
- 生成物：`include/glad/gl.h`、`include/KHR/khrplatform.h`、`src/gl.c`。
- 使用方：`src/render`，通过 `#include <glad/gl.h>` 并调用 `gladLoadGL(glfwGetProcAddress)`。
