#pragma once
#include <catch2/catch_test_macros.hpp>
#include <csignal>
#include <string>
#if defined(__unix__)
#include <cerrno>
#include <sys/resource.h>
#include <sys/wait.h>
#include <unistd.h>
#endif

// 引擎致命错误不是异常：在独立进程中测试错误路径，
// 必须同时检查错误日志和 SIGABRT，不能把任意崩溃都视为测试通过。
template <typename Function>
bool RunsIntoFatalEngineError(Function &&function)
{
#if defined(__unix__)
    int descriptors[2];
    if (pipe(descriptors)!=0) return false;
    const pid_t child=fork();
    if (child<0) { close(descriptors[0]); close(descriptors[1]); return false; }
    if (child==0)
    {
        close(descriptors[0]);
        dup2(descriptors[1],STDOUT_FILENO);
        dup2(descriptors[1],STDERR_FILENO);
        close(descriptors[1]);
        const rlimit limit{0,0};
        setrlimit(RLIMIT_CORE,&limit);
        std::signal(SIGABRT,SIG_DFL);
        function();
        _exit(0);
    }
    close(descriptors[1]);
    std::string output;
    char buffer[1024];
    ssize_t count;
    while ((count=read(descriptors[0],buffer,sizeof(buffer)))!=0)
    {
        if (count>0) output.append(buffer,static_cast<size_t>(count));
        else if (errno!=EINTR) break;
    }
    close(descriptors[0]);
    int status=0;
    pid_t waited;
    do { waited=waitpid(child,&status,0); } while (waited<0 && errno==EINTR);
    return waited==child && WIFSIGNALED(status) && WTERMSIG(status)==SIGABRT &&
           output.find("Fatal engine error:")!=std::string::npos;
#else
    SKIP("Fatal engine error subprocess tests require POSIX");
    return false;
#endif
}

#if defined(__unix__)
#define REQUIRE_ENGINE_FATAL(...) REQUIRE(RunsIntoFatalEngineError([&] { (void)(__VA_ARGS__); }))
#else
#define REQUIRE_ENGINE_FATAL(...) SKIP("Fatal engine error subprocess tests require POSIX")
#endif
