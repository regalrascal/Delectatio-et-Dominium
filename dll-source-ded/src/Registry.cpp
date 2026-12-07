#include "PCH.h"
#include "Registry.h"

#include <algorithm>
#include <cctype>

namespace DeD
{
	std::string Registry::Key(std::string_view a_s)
	{
		std::string k;
		k.reserve(a_s.size());
		for (char c : a_s) {
			if (c == ' ' || c == '\t' || c == '\r' || c == '\n') continue;
			k.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(c))));
		}
		return k;
	}

	bool Registry::RegisterModule(std::string_view a_id, std::uint32_t a_host, std::string_view a_servicesCsv)
	{
		const auto id = Key(a_id);
		if (id.empty()) return false;
		std::size_t n = 0;
		{
			std::lock_guard lk(m_mx);
			m_modules[id] = a_host;
			std::string cur;
			auto flush = [&]() {
				const auto s = Key(cur);
				if (!s.empty()) { m_services[s] = a_host; ++n; }
				cur.clear();
			};
			for (char c : a_servicesCsv) {
				if (c == ',') flush(); else cur.push_back(c);
			}
			flush();
		}
		SKSE::log::info("[DeDService][REGISTRY] module '{}' registered (host 0x{:08X}, {} service(s): {}) -- S457", id, a_host, n,
			std::string(a_servicesCsv));
		return true;
	}

	std::uint32_t Registry::ModuleHost(std::string_view a_id) const
	{
		std::lock_guard lk(m_mx);
		const auto it = m_modules.find(Key(a_id));
		return it == m_modules.end() ? 0 : it->second;
	}

	bool Registry::ModuleActive(std::string_view a_id) const
	{
		std::lock_guard lk(m_mx);
		return m_modules.count(Key(a_id)) != 0;
	}

	void Registry::SetService(std::string_view a_service, bool a_on, std::uint32_t a_host)
	{
		const auto s = Key(a_service);
		if (s.empty()) return;
		bool changed = false;
		{
			std::lock_guard lk(m_mx);
			const auto it = m_services.find(s);
			if (a_on) {
				changed = it == m_services.end() || it->second != a_host;
				m_services[s] = a_host;
			} else if (it != m_services.end()) {
				m_services.erase(it);
				changed = true;
			}
		}
		if (changed) SKSE::log::info("[DeDService][REGISTRY] service '{}' {} (host 0x{:08X}) -- S457", s, a_on ? "on" : "off", a_host);
	}

	bool Registry::HasService(std::string_view a_service) const
	{
		std::lock_guard lk(m_mx);
		return m_services.count(Key(a_service)) != 0;
	}

	std::uint32_t Registry::ServiceHost(std::string_view a_service) const
	{
		std::lock_guard lk(m_mx);
		const auto it = m_services.find(Key(a_service));
		return it == m_services.end() ? 0 : it->second;
	}

	std::vector<std::string> Registry::ModuleIDs() const
	{
		std::vector<std::string> v;
		{
			std::lock_guard lk(m_mx);
			for (const auto& [id, host] : m_modules) v.push_back(id);
		}
		std::sort(v.begin(), v.end());
		return v;
	}

	void Registry::Clear()
	{
		std::lock_guard lk(m_mx);
		m_modules.clear();
		m_services.clear();
	}
}
