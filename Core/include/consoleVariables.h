#pragma once

#include "config.h"
#include "hash.h"

#include <atomic>
#include <shared_mutex>
#include <string>
#include <unordered_map>

namespace PlainEngine
{
    struct CVarKey
    {
        StringId file;
        StringId section;
        StringId key;

        friend bool operator==(const CVarKey&, const CVarKey&) = default;
    };
}

namespace std
{
    template <>
    struct hash<PlainEngine::CVarKey>
    {
        size_t operator()(const PlainEngine::CVarKey& key) const
        {
            size_t seed = 0;
            seed = PlainEngine::hash_combine(seed, key.file.view());
            seed = PlainEngine::hash_combine(seed, key.section.view());
            seed = PlainEngine::hash_combine(seed, key.key.view());
            return seed;
        }
    };
}

namespace PlainEngine
{
    enum class ConsoleVariableType
    {
        integer,
        floatingPoint,
        string
    };

    class ConsoleVariableManager;

    class ConsoleVariableBase
    {
    public:
        virtual ~ConsoleVariableBase();

        ConsoleVariableBase(const ConsoleVariableBase&) = delete;
        ConsoleVariableBase& operator=(const ConsoleVariableBase&) = delete;
        ConsoleVariableBase(ConsoleVariableBase&&) = delete;
        ConsoleVariableBase& operator=(ConsoleVariableBase&&) = delete;

        virtual ConsoleVariableType getType() const = 0;
        virtual bool trySet(const ConfigValue& value) = 0;

    protected:
        explicit ConsoleVariableBase(CVarKey key);

    private:
        friend class ConsoleVariableManager;

    };

    class ConsoleVariableInt final : public ConsoleVariableBase
    {
    public:
        ConsoleVariableInt(
            CVarKey key,
            int defaultValue);

        ~ConsoleVariableInt() override = default;

        ConsoleVariableType getType() const override
        {
            return ConsoleVariableType::integer;
        }

        int get() const;
        void set(int newValue);
        bool trySet(const ConfigValue& value) override;

    private:
        std::atomic<int> _value;
    };

    class ConsoleVariableFloat final : public ConsoleVariableBase
    {
    public:
        ConsoleVariableFloat(
            CVarKey key,
            float defaultValue);

        ~ConsoleVariableFloat() override = default;

        ConsoleVariableType getType() const override
        {
            return ConsoleVariableType::floatingPoint;
        }

        float get() const;
        void set(float newValue);
        bool trySet(const ConfigValue& value) override;

    private:
        std::atomic<float> _value;
    };

    class ConsoleVariableString final : public ConsoleVariableBase
    {
    public:
        ConsoleVariableString(
            CVarKey key,
            std::string defaultValue);

        ~ConsoleVariableString() override = default;

        ConsoleVariableType getType() const override
        {
            return ConsoleVariableType::string;
        }

        std::string get() const;
        void set(std::string newValue);
        bool trySet(const ConfigValue& value) override;

    private:
        mutable std::shared_mutex _mutex;
        std::string _value;
    };

    class ConsoleVariableManager
    {
    public:
        static ConsoleVariableManager& Get();

        ConsoleVariableManager(const ConsoleVariableManager&) = delete;
        ConsoleVariableManager& operator=(const ConsoleVariableManager&) = delete;
        ConsoleVariableManager(ConsoleVariableManager&&) = delete;
        ConsoleVariableManager& operator=(ConsoleVariableManager&&) = delete;

        ConsoleVariableInt* findInt(
            CVarKey key) const;

        ConsoleVariableFloat* findFloat(
            CVarKey key) const;

        ConsoleVariableString* findString(
            CVarKey key) const;

        void useConfig(const Config& config);

    private:
        ConsoleVariableManager() = default;
        void registerVariable(
            CVarKey key,
            ConsoleVariableBase& variable);
        void unregisterVariable(ConsoleVariableBase& variable);
        ConsoleVariableBase* findVariable(
            CVarKey key,
            ConsoleVariableType type) const;

        mutable std::shared_mutex _mutex;
        std::unordered_map<CVarKey, ConsoleVariableBase*> _variables;

        friend class ConsoleVariableBase;
    };
}
