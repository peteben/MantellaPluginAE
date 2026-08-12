#include <Windows.h>
#include <codecvt>
#include <comutil.h>
#include <KnownFolders.h>
#include <ShlObj.h>
#include <TlHelp32.h>
#include <iostream>


// Function to convert wchar_t* to std::string
std::string WideStringToString(const wchar_t* wideString) {
    char str[MAX_PATH];
    WideCharToMultiByte(CP_UTF8, 0, wideString, -1, str, MAX_PATH, NULL, NULL);
    //std::wstring_convert<std::codecvt_utf8<wchar_t>> converter;
    //return converter.to_bytes(wideString);
    return std::string(str);
};


/**
* Set the environment path to store Mantella.exe data
*
* When Pyinstaller .exes are run, temporary files are stored in AppData\Local\Temp by default.
* When an exe gracefully exits, these files are automatically deleted.
* However, when players close Mantella.exe manually, these files get left behind,
* so they must be identified and deleted when Mantella.exe is next run.
* Changing the storage location of these temporary files
* provides transparency to the files Mantella.exe is creating and deleting.
**/
bool SetEnvironmentTempPath() {
    PWSTR documentsPath = nullptr;
    char newTempPath[MAX_PATH];
    std::string snewTempPath;

    // Get the path to the Documents folder
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_Documents, 0, NULL, &documentsPath))) {
        wchar_t* docPath = _wcsdup(documentsPath);
        _wcslwr_s(docPath, wcslen(docPath)+1);

        bool useSecondary = wcsstr(docPath, L"onedrive") != nullptr;

        free(docPath);

        if (useSecondary) {
            // Don't use the Documents path if it is synced to OneDrive (cloud)
            // The large temp files can easily overflow the default 5GB free allocation
            // Also, the temporary voice files get created, renamed and deleted rapidly,
            // making it difficult for Onedrive and causing problems with locked files
            REX::INFO("OneDrive detected!");
        }
        else {
            std::wcstombs(newTempPath, documentsPath, 256);
            snewTempPath.assign(newTempPath);
            snewTempPath += "\\My Games\\Mantella\\data\\tmp";

            // Attempt to create the directory path if it doesn't exist
            try {
                std::filesystem::create_directories(snewTempPath);
            }
            catch (const std::filesystem::filesystem_error& e) {
                std::cerr << "Failed to create directory path: " << snewTempPath << ". Error: " << e.what() << std::endl;
                std::cerr << "Falling back to system temporary directory." << std::endl;
                useSecondary = true;
            }
        }
        CoTaskMemFree(documentsPath);  // Release the memory

        if (useSecondary) {            // Fallback to system temp directory
            char tempPath[MAX_PATH];
            if (GetTempPath(MAX_PATH, tempPath) != 0) {
                snewTempPath = std::string(tempPath) + "Mantella";
                try {
                    std::filesystem::create_directories(snewTempPath);
                }
                catch (const std::filesystem::filesystem_error& e) {
                    std::cerr << "Failed to create fallback directory: " << snewTempPath << ". Error: " << e.what()
                        << std::endl;
                    return false;
                }
            }
            else {
                std::cerr << "Failed to get system temporary directory." << std::endl;
                return false;
            }
        }
    }
    else {
        std::cerr << "Failed to get Documents folder path." << std::endl;
        return false;
    }

    REX::INFO("Mantella temp files in {}", snewTempPath.c_str());
    // Set new TEMP and TMP environment variables for the current process
    if (!SetEnvironmentVariable("TEMP", snewTempPath.c_str()) || !SetEnvironmentVariable("TMP",snewTempPath.c_str())) {
        std::cerr << "Failed to set TEMP/TMP environment variables." << std::endl;
        return false;
    }

    return true;
};


// Common function to get module directory
std::string GetModuleDirectoryBase(int levels_up) {
    CHAR path[MAX_PATH];
    HMODULE hModule = NULL;

    // Get handle to the current module (DLL)
    if (GetModuleHandleEx(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
        (LPCSTR)&GetModuleDirectoryBase, &hModule) == 0) {
        return "";
    }

    // Get the path to the current module (DLL)
    DWORD size = GetModuleFileName(hModule, path, MAX_PATH);
    if (size == 0) {
        return "";
    }

    // Convert path to std::wstring for easier manipulation
    std::string wpath(path);

    // Use filesystem to obtain the directory part of the path
    std::filesystem::path fs_path(path);
    for (int i = 0; i < levels_up; ++i) {
        fs_path = fs_path.parent_path();
    }

    return fs_path.string();
};


// Helper function to retrieve the current module's directory
std::string GetCurrentModuleDirectory() {
    return GetModuleDirectoryBase(1);  // Go up one level (parent directory)
};


// Helper function to retrieve the top-level game directory
std::string GetTopLevelDirectory() {
    return GetModuleDirectoryBase(4);  // Go up four levels to game directory
};

// Finds all running processes called 'Mantella.exe'. It should be pretty safe to assume that ours are the only ones running on the system.
// Acquires HANDLE's with PROCESS_QUERY_INFORMATION and PROCESS_TERMINATE access rights to them.
std::vector<HANDLE> LocateExistingMantellaProcesses() {
    PROCESSENTRY32 entry;
    entry.dwSize = sizeof(PROCESSENTRY32);

    HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    std::vector<HANDLE> result;
    if (Process32First(snapshot, &entry) == TRUE) {
        while (Process32Next(snapshot, &entry) == TRUE) {
            //_bstr_t b(entry.szExeFile);
            std::string fileName = entry.szExeFile;
            if (_stricmp(fileName.c_str(), "Mantella.exe") == 0) {
                result.push_back(OpenProcess(PROCESS_QUERY_INFORMATION | PROCESS_TERMINATE, FALSE, entry.th32ProcessID));
            }
        }
    }

    CloseHandle(snapshot);

    return result;
};

/**
* Launch Mantella.exe
* This is explicitely called when the player requests a restart.
* So, kill any existing instances of Mantella.exe and start a new one with the --integrated parameter.
* 
**/
bool LaunchMantellaExe() {
    STARTUPINFO si = { 0 };
    PROCESS_INFORMATION pi = { 0 };
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESHOWWINDOW;
    si.wShowWindow = SW_SHOWMINNOACTIVE;  // SW_HIDE  SW_SHOWNORMAL SW_SHOWNOACTIVATE

    std::string moduleDir = GetCurrentModuleDirectory();
    std::string skyrimDir = GetTopLevelDirectory();
    std::string exePath = moduleDir + "\\MantellaSoftware\\Mantella.exe";  // Construct the full path to Mantella.exe


    if (!SetEnvironmentTempPath()) {
        return false;  // TODO: Handle error
    }

    // Convert the full path to a narrow string for printing (optional)
    //std::wstring_convert<std::codecvt_utf8<wchar_t>> converter;
    std::string exePathStr = exePath.c_str();
    // Convert and print the full path attempting to launch
    std::string exePathStr2 = exePath.c_str();
    REX::INFO("EXE path: {}", exePathStr2);
    RE::ConsoleLog::GetSingleton()->PrintLine(("Attempting to launch: " + exePathStr2).c_str());

    const char* params = "--integrated";

    std::string commandLine = exePath + " " + params;

    std::vector<HANDLE> currentMantellaProcesses = LocateExistingMantellaProcesses();
    // Check if Mantella.exe is already running and if yes, close all of them
    for (const HANDLE& currentMantellaProcess : currentMantellaProcesses) {
        if (currentMantellaProcess != NULL) {
            DWORD exitCode;
            if (GetExitCodeProcess(currentMantellaProcess, &exitCode) && exitCode == STILL_ACTIVE) {
                // Mantella.exe is still running, terminate it
                if (!TerminateProcess(currentMantellaProcess, 0)) {
                    std::stringstream ss;
                    ss << "Failed to terminate existing Mantella.exe process. TerminateProcess error: "
                        << GetLastError();
                    RE::ConsoleLog::GetSingleton()->PrintLine(ss.str().c_str());
                }
                WaitForSingleObject(currentMantellaProcess, INFINITE);  // Ensure the process is completely terminated
                RE::ConsoleLog::GetSingleton()->PrintLine("Existing Mantella.exe process terminated.");
            }
            else {
                // Process is not active, close the handle
            }
            CloseHandle(currentMantellaProcess);
        }
    }

    // Start Mantella.exe
    if (!CreateProcess(NULL, &commandLine[0], NULL, NULL, FALSE, CREATE_NEW_CONSOLE, NULL, moduleDir.c_str(), &si, &pi)) {
        std::stringstream ss;
        ss << "Failed to launch Mantella.exe. CreateProcess error: " << GetLastError();
        RE::ConsoleLog::GetSingleton()->PrintLine(ss.str().c_str());
        return false;
    }
    else {
        SetConsoleTitle("Mantella");
    }

    //Close thread handle
    CloseHandle(pi.hThread);

    return true;
};

// Automatically launch Mantella.exe when the game data is ready, but only if there are no other running instances of it.
// This allows us to avoid forcing the integrated Mantella.exe to spawn when players have already launched a standalone instance of it, which they might want to do for testing purposes or to use it with other games.

void OnGameDataReadyLauncher() {
	REX::INFO("OnGameDataReadyLauncher called");
    //Get running instances of Mantella.exe here. In case there are any, we don't force spawn the integrated one.
    std::vector<HANDLE> existingProcesses = LocateExistingMantellaProcesses();
    if (existingProcesses.size() == 0) {
        REX::INFO("Launching EXE");
        // Attempt to launch Mantella.exe when the game data is loaded
        if (LaunchMantellaExe()) {
            RE::ConsoleLog::GetSingleton()->PrintLine("Mantella.exe launched successfully!");
            }
        else {
            RE::ConsoleLog::GetSingleton()->PrintLine("Failed to launch Mantella.exe.");
            }
        }
    else {
        for (const HANDLE& i : existingProcesses) CloseHandle(i);//close the acquired handles, we will get new ones on a potential restart
        RE::ConsoleLog::GetSingleton()->PrintLine("Found running instance of Mantella.exe. Not starting a new one. You can still restart it from the MCM.");
        }

    };


bool LaunchMantellaExePapyrus(std::monostate) {
    return LaunchMantellaExe();
};


bool RegisterLauncherFunctions(std::string moduleName, RE::BSScript::IVirtualMachine* a_vm) {
    a_vm->BindNativeMethod(moduleName, "LaunchMantellaExe", LaunchMantellaExePapyrus, true);
    return true;
}
