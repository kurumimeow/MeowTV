//#ifdef _MSC_VER
//#pragma comment(linker, "/SUBSYSTEM:WINDOWS /ENTRY:mainCRTStartup")
//#endif
#include "app/Application.hpp"

int main()
{
    MeowTV::Application app;

    if (!app.Initialize())
        return -1;

    app.Run();

    app.Shutdown();

    return 0;
}
