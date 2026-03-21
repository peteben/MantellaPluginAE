#pragma once
#include <F4SE/API.h>
#include <F4SE/interfaces.h>
#include <RE/B/BSScriptUtil.h>

/*
Functions for calling Papyrus functions from C++

Usage: in Papyrus, use 'RegisterForExternalEvent'
in C++, call 'SendPapyrusExternalEvent'
*/


// Call all the Papyrus functions registered with a_eventName
// Call RegisterForExternalEvent to register Papyrus functions to be called.

template <class... Args>
void SendPapyrusExternalEvent(std::string a_eventName, Args... a_args) {
	auto const papyrus = F4SE::GetPapyrusInterface();
	auto*      vm = RE::GameVM::GetSingleton()->GetVM().get();

	struct PapyrusEventData {
		RE::BSScript::IVirtualMachine*           vm;
		RE::BSScrapArray<RE::BSScript::Variable> argsPacked;
		};
	PapyrusEventData evntData;

	evntData.argsPacked = RE::BSScript::detail::PackVariables(a_args...);
	evntData.vm = vm;

	papyrus->GetExternalEventRegistrations(
		a_eventName, &evntData,
		[](uint64_t handle, const char* scriptName, const char* callbackName, void* dataPtr) {
			PapyrusEventData* d = static_cast<PapyrusEventData*>(dataPtr);
			d->vm->DispatchMethodCall(
				handle, scriptName, callbackName,
				[&](RE::BSScrapArray<RE::BSScript::Variable>& a_out) {
					a_out = d->argsPacked;
					return true;
				},
				nullptr);
		});
	}
