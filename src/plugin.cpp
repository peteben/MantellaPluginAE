#include <stdio.h>

#define DLLEXPORT __declspec(dllexport)

extern void initDetours(void);
extern void initSettings();
extern void RegisterCrosshair();
extern bool RegisterInfoPatcherFunctions(std::string moduleName, RE::BSScript::IVirtualMachine* a_VM);
extern bool RegisterHTTPFunctions(std::string moduleName, RE::BSScript::IVirtualMachine* a_VM);
extern bool RegisterLauncherFunctions(std::string moduleName, RE::BSScript::IVirtualMachine* a_vm);
extern void OnGameDataReadyVanilla();
extern void OnGameDataReadyLauncher();
extern void OnPostLoadGameVanilla();


void MessageHandler(F4SE::MessagingInterface::Message* a_msg) {
    if (!a_msg) {
        return;
        }

    switch (a_msg->type) {

        case F4SE::MessagingInterface::kGameDataReady:
            REX::INFO("GameDataReady");
            initSettings();
            OnGameDataReadyLauncher();
            OnGameDataReadyVanilla();
            RegisterCrosshair();
            break;
        case F4SE::MessagingInterface::kPostLoadGame:
            OnPostLoadGameVanilla();
            break;
        case F4SE::MessagingInterface::kNewGame:
            RegisterCrosshair();
            break;
        }
    }

extern std::string GetVanillaDialogue(std::monostate);

bool Bind(RE::BSScript::IVirtualMachine* vm) {
    std::string className = "MantellaPlugin";

    RegisterInfoPatcherFunctions(className, vm);
    RegisterHTTPFunctions(className, vm);
    RegisterLauncherFunctions(className, vm);
    vm->BindNativeMethod(className, "GetVanillaDialogue", GetVanillaDialogue, true);

    return true;
};

extern "C" DLLEXPORT bool F4SEAPI F4SEPlugin_Load(const F4SE::LoadInterface* a_f4se) {
    F4SE::Init(a_f4se);

    //init_log();

    F4SE::GetPapyrusInterface()->Register(Bind);
    F4SE::GetMessagingInterface()->RegisterListener(MessageHandler);
	
    REX::INFO("MantellaPlugin loaded");

    return true;
};

// Only used by F4SE 0.7.1 and above
//
//extern "C" DLLEXPORT  constinit auto F4SEPlugin_Version = []() noexcept {
//    F4SE::PluginVersionData data{};
//
//    data.PluginName("MantellaPlugin");
//    data.PluginVersion(REL::Version(1,0,0));
//    data.AuthorName("Peteben");
//    data.UsesAddressLibrary(true);
//    data.UsesSigScanning(false);
//    data.IsLayoutDependent(true);
//    data.HasNoStructUse(false);
//    data.CompatibleVersions({ F4SE::RUNTIME_LATEST});
//
//    return data;
//}();
//
