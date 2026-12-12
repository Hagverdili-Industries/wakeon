// Cross-platform mock `ssh` executable used by tst_wakeon on both Linux and Windows.
#include <cstdio>
#include <cstring>
#include <string>

int main(int argc, char *argv[])
{
    if (argc < 3) {
        std::fprintf(stderr, "mock_ssh: insufficient arguments\n");
        return 255;
    }

    const std::string targetArg = argv[argc - 2];
    const std::string commandArg = argv[argc - 1];

    if (targetArg.rfind("baduser@", 0) == 0) {
        std::fprintf(stderr, "Permission denied (publickey).\n");
        return 255;
    }

    if (commandArg == "echo wakeon-ssh-ok") {
        std::printf("wakeon-ssh-ok\n");
        return 0;
    }

    if (commandArg.find("drop255") != std::string::npos) {
        std::fprintf(stderr, "Connection to 127.0.0.1 closed by remote host.\n");
        return 255;
    }

    return 0;
}
