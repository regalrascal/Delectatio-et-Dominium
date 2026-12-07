#pragma once
// S457 (module separation L2, ruling D5): the module registry. Each module's host quest registers itself (its OnInit
// and its PlayerRef alias's OnPlayerLoadGame, DeD_ModuleLoadAlias) and names the services it offers. Other modules ask
// the registry (HasService / ServiceHost) instead of reading another module's plugin. In memory only: cleared before
// every load, refilled as the hosts re-arm. Nothing here knows a module.
#include <cstdint>
#include <mutex>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace DeD
{
	class Registry
	{
	public:
		static Registry& GetSingleton()
		{
			static Registry r;
			return r;
		}

		bool          RegisterModule(std::string_view a_id, std::uint32_t a_hostFormID, std::string_view a_servicesCsv);
		std::uint32_t ModuleHost(std::string_view a_id) const;
		bool          ModuleActive(std::string_view a_id) const;
		void          SetService(std::string_view a_service, bool a_on, std::uint32_t a_hostFormID);
		bool          HasService(std::string_view a_service) const;
		std::uint32_t ServiceHost(std::string_view a_service) const;
		std::vector<std::string> ModuleIDs() const;   // sorted
		void          Clear();          // kPreLoadGame

	private:
		static std::string Key(std::string_view a_s);
		mutable std::mutex                             m_mx;
		std::unordered_map<std::string, std::uint32_t> m_modules;    // id -> host form
		std::unordered_map<std::string, std::uint32_t> m_services;   // service -> host form
	};
}
