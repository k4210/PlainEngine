#include "consoleVariables.h"

#include "config.h"
#include "log.h"

#include <mutex>
#include <string>
#include <utility>
#include <variant>

namespace PlainEngine
{
    ConsoleVariableBase::ConsoleVariableBase(
        CVarKey key)
    {
        ConsoleVariableManager::Get().registerVariable(key, *this);
    }

    ConsoleVariableBase::~ConsoleVariableBase()
    {
        ConsoleVariableManager::Get().unregisterVariable(*this);
    }

    ConsoleVariableInt::ConsoleVariableInt(
        CVarKey key,
        int defaultValue)
        : ConsoleVariableBase{key}
        , _value{defaultValue}
    {
    }

    int ConsoleVariableInt::get() const
    {
        return _value.load(std::memory_order_relaxed);
    }

    void ConsoleVariableInt::set(int newValue)
    {
        _value.store(newValue, std::memory_order_relaxed);
    }

    bool ConsoleVariableInt::trySet(const ConfigValue& value)
    {
        if (const int* integerValue = std::get_if<int>(&value))
        {
            set(*integerValue);
            return true;
        }

        return false;
    }

    ConsoleVariableFloat::ConsoleVariableFloat(
        CVarKey key,
        float defaultValue)
        : ConsoleVariableBase{key}
        , _value{defaultValue}
    {
    }

    float ConsoleVariableFloat::get() const
    {
        return _value.load(std::memory_order_relaxed);
    }

    void ConsoleVariableFloat::set(float newValue)
    {
        _value.store(newValue, std::memory_order_relaxed);
    }

    bool ConsoleVariableFloat::trySet(const ConfigValue& value)
    {
        if (const float* floatingPointValue = std::get_if<float>(&value))
        {
            set(*floatingPointValue);
            return true;
        }

        if (const int* integerValue = std::get_if<int>(&value))
        {
            set(static_cast<float>(*integerValue));
            return true;
        }

        return false;
    }

    ConsoleVariableString::ConsoleVariableString(
        CVarKey key,
        std::string defaultValue)
        : ConsoleVariableBase{key}
        , _value{std::move(defaultValue)}
    {
    }

    std::string ConsoleVariableString::get() const
    {
        const std::shared_lock lock{_mutex};
        return _value;
    }

    void ConsoleVariableString::set(std::string newValue)
    {
        const std::unique_lock lock{_mutex};
        _value = std::move(newValue);
    }

    bool ConsoleVariableString::trySet(const ConfigValue& value)
    {
        if (const auto* stringValue = std::get_if<std::string>(&value))
        {
            set(*stringValue);
            return true;
        }
        return false;
    }

    ConsoleVariableManager& ConsoleVariableManager::Get()
    {
        static ConsoleVariableManager manager;
        return manager;
    }

    void ConsoleVariableManager::registerVariable(
        CVarKey variableKey,
        ConsoleVariableBase& variable)
    {
        bool isDuplicate = false;
        {
            const std::unique_lock lock{_mutex};
            const auto existing = _variables.find(variableKey);
            if (existing != _variables.end())
            {
                if (existing->second == &variable)
                    return;

                isDuplicate = true;
            }
            else
            {
                _variables.emplace(variableKey, &variable);
            }
        }
        if (isDuplicate)
        {
            Error(
                "ConsoleVar"_id,
                "Duplicate console variable [{}][{}][{}]",
                variableKey.file,
                variableKey.section,
                variableKey.key);
        }
    }

    ConsoleVariableInt* ConsoleVariableManager::findInt(
        CVarKey key) const
    {
        return static_cast<ConsoleVariableInt*>(
            findVariable(key, ConsoleVariableType::integer));
    }

    ConsoleVariableFloat* ConsoleVariableManager::findFloat(
        CVarKey key) const
    {
        return static_cast<ConsoleVariableFloat*>(
            findVariable(key, ConsoleVariableType::floatingPoint));
    }

    ConsoleVariableString* ConsoleVariableManager::findString(
        CVarKey key) const
    {
        return static_cast<ConsoleVariableString*>(
            findVariable(key, ConsoleVariableType::string));
    }

    ConsoleVariableBase* ConsoleVariableManager::findVariable(
        CVarKey key,
        ConsoleVariableType type) const
    {
        const std::shared_lock lock{_mutex};
        const auto found = _variables.find(key);
        if (found == _variables.end() ||
            found->second->getType() != type)
            return nullptr;

        return found->second;
    }

    void ConsoleVariableManager::useConfig(const Config& config)
    {
        const std::shared_lock lock{_mutex};
        for (const auto& [key, variable] : _variables)
        {
            const auto value = config.find(
                key.file, key.section, key.key);
            if (value && !variable->trySet(*value))
            {
                Warning(
                    "ConsoleVar"_id,
                    "Config value [{}][{}][{}] has an incompatible type",
                    key.file,
                    key.section,
                    key.key);
            }
        }
    }

    void ConsoleVariableManager::unregisterVariable(
        ConsoleVariableBase& variable)
    {
        const std::unique_lock lock{_mutex};
        std::erase_if(
            _variables,
            [&variable](const auto& entry)
            {
                return entry.second == &variable;
            });
    }
}
