# Windows x64 开发与回归

使用 VS x64 Developer Command Prompt，依赖见同级 eziapp-builder/README.md。

~~~bat
cmake -S . -B build/check -G Ninja -DCMAKE_TOOLCHAIN_FILE=D:/vcpkg/scripts/buildsystems/vcpkg.cmake -DVCPKG_TARGET_TRIPLET=x64-windows-static -DCMAKE_BUILD_TYPE=Release -DCMAKE_MSVC_RUNTIME_LIBRARY=MultiThreaded
cmake --build build/check --target eziapp-npm-dev-winx64 eziapp-npm-release-winx64 ezi-policy-tests
ctest --test-dir build/check --output-on-failure
~~~

## 生命周期

- Dev：Builder 传入本地开发源及按项目路径和包名生成的 devId，不查安装登记。Release：核对 MSI 写入的 HKCU\Software\EziApp\Installed\包名 下的 Instance 和 Executable；缺失或不匹配就退出，不清数据、不改登记。包名和路径不证明发布者身份。
- %LOCALAPPDATA%\EziApp\Dev\项目标识 或 Data\ProductCode 下的 WebView2 和 window.json 互相独立。旧 %APPDATA%\EziApps 不迁移、不删除。窗口位置写失败不影响退出。
- Application 拥有窗口；WebView 完成回调只保存弱引用。环境初始化完成后才创建主窗口，注入完成后才导航。关闭全部窗口先询问，允许后才销毁，最后统一退出消息循环并关闭 COM。
- 权限默认拒绝，允许一次不写入 WebView 配置；键盘和鼠标配置是交互选项，并非应用安全隔离。

## 发布前人工检查（建议 Windows 虚拟机）

取消安装不留文件；安装后核对菜单和卸载入口；尝试不同 ProductCode 同包名的冲突；把窗口从 100% 拖至 150% DPI 并恢复；创建子窗后马上关闭，反复创建/销毁、切换透明背景和子菜单并观察 GDI 对象和内存；托盘退出时在第二个窗口取消，检查所有窗口仍在；确认请求关闭和拒绝均不授权；卸载后不应残留登记、程序或快捷方式，用户数据应保留。
