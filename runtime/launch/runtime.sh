#!/bin/sh
# 只从游戏自身的目录查找打包库；不要求安装开发环境或指定项目参数。
bundle_dir=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd) || exit 1
export LD_LIBRARY_PATH="$bundle_dir/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
exec "$bundle_dir/runtime.bin" "$@"
