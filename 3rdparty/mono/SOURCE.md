# Windows Mono bundle

Version: Mono 6.12.0.206, Windows x64 (official Mono Project release).

Upstream installer:
https://download.mono-project.com/archive/6.12.0/windows-installer/mono-6.12.0.206-x64-0.msi

Installer SHA256:
`4125f57d97cfa88257915edc969e913de198cd8e22396a29849037479a0ac368`

`packages/mono-6.12.0.206-windows-x64.zip` is a Git LFS asset. It contains
unmodified files extracted from the installer: the x64 embedding DLL and import
library, MonoPosixHelper, embedding headers, Mono 4.5 assemblies/configuration
(including Facades), and the upstream license/patent notices. Development tools,
debug symbols, other framework profiles, and system redistributables are omitted.
The C# compiler is provided by the Visual Studio build toolchain.

Source and notices:
https://github.com/mono/mono/tree/mono-6.12.0.206

CMake extracts the bundle into the build directory. An explicit
`-DZAFKIEL_MONO_ROOT=...` can still select another complete x64 Mono SDK.
Linux continues to use the existing Linux library and host Mono assemblies.
