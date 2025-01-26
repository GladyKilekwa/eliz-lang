#pragma once

#include <iostream>
#include <string>
#include <map>
#include <unordered_map>
#include <vector>
#include <array>
#include <iterator>
#include <fstream>
#include <sstream>
#include <regex>
#include <optional>
#include <stdexcept>
#include <limits>
#include <cstdint>
#include <type_traits>
#include <initializer_list>
#include <cassert>
#include <cmath>
#include <ctime>
#include <typeinfo>
#include <chrono>
#include <stack>
#include <functional>

#define __BASIC_VERSION "1.0.0"

#if defined(WIN32) || defined(_WIN32) || defined(__WIN32__) || defined(__NT__)
#define __BASIC_WINDOWS
#include <windows.h>

#include <filesystem>
namespace STDFS = std::filesystem;

#else

#include <experimental/filesystem>
namespace STDFS = std::experimental::filesystem;

#endif

// Copyright (C) 2001-2021 Free Software Foundation, Inc.
namespace std
{
    string to_string(std::basic_string<char> &s__)
    {
        return s__;
    }
}
// -------------------------------------------------------

// HYCO-CORP
// BASIC Library v1.0.0
// Made by Glady a.k.a "Gkcrafting"
// Hyco-corp/GK-FOUNDATION 2022
// July 2022
// Copyright (C) 2022 Hyco-corp

// BASIC Library makes it easy for tasks that are difficult and tedious.
namespace bsc
{

    // Create a triplet of different types
    template <typename T1, typename T2, typename T3>
    class triplet
    {
    public:
        triplet(T1 first, T2 second, T3 third)
            : first(first), second(second), third(third)
        {
        }

        triplet() = default;

        bool operator==(triplet<T1, T2, T3> t)
        {
            return (
                this->first == t.first &&
                this->second == t.second &&
                this->third == t.third);
        }

        void operator=(triplet<T1, T2, T3> t)
        {
            this->first = t.first;
            this->second = t.second;
            this->third = t.third;
        }

        auto toString() -> std::string
        {
            std::ostringstream ss;
            ss << std::boolalpha << "{ " << this->first << ", " << this->second << ", " << this->third << " }" << std::noboolalpha;
            return ss.str();
        }

        T1 first;
        T2 second;
        T3 third;
    };

    // Variant of std::map using bsc::triplet
    template <typename T1, typename T2, typename T3>
    class triplet_map : public std::vector<triplet<T1, T2, T3>>
    {
    public:
        triplet_map(std::initializer_list<triplet<T1, T2, T3>> values = {})
        {
            for (auto t : values)
            {
                this->push_back(t);
            }
        }

        // Return the triplet where the first element/key is equal to `_v`
        triplet<T1, T2, T3> &operator[](T1 _v)
        {
            for (auto x{this->begin()}; x != this->end(); x++)
            {
                if (x->first == _v)
                    return *x;
            }

            // "BASIC_WARNING: Could not find triplet using key (returning first element)"
            return *this->begin();
        }

        // Find a certain triplet in the map using a key
        // and returns an iterator to that triplet
        // If nothing was found, returns `end()`
        auto find(T1 _v)
        {
            return std::find_if(this->begin(), this->end(), [&_v](triplet<T1, T2, T3> _t)
                                { return _t.first == _v; });
        }

        auto count(T1 _v)
        {
            return std::count_if(this->begin(), this->end(), [&_v](triplet<T1, T2, T3> _t)
                                 { return _t.first == _v; });
        }
    };

    // Returns the string between "start_i__" index and "last_i__"
    std::string getSubstr(std::string str__, unsigned int start_i__, unsigned int last_i__)
    {
        std::string res;

        for (unsigned int i{start_i__}; i <= last_i__; i++)
        {
            res += str__[i];
        }

        return res;
    }

    // Split a string and returns `std::vector<std::string>`.
    // `str__` is the string to split.
    std::vector<std::string> split(std::string str__, char del = ',')
    {
        if (str__.empty())
            return {};

        std::vector<std::string> res;
        std::string s;

        for (auto it = str__.begin(); it != str__.end(); it++)
        {
            if (*it == del)
            {
                if (!s.empty())
                {
                    res.push_back(s);
                    s.clear();
                }
                continue;
            }
            s += *it;
        }

        if (!s.empty())
        {
            res.push_back(s);
        }

        return res;
    }

    // Returns an array of groups of two integers
    std::vector<std::vector<int>> findEnterclosed(std::string str__, char ch1, char ch2)
    {
        std::vector<std::vector<int>> res;
        std::vector<int> __temp__;

        for (long int i{0}; i < str__.size(); i++)
        {
            if (str__[i] == ch1 && __temp__.size() == 0)
            {
                __temp__.push_back(i);
            }
            else if (str__[i] == ch2 && __temp__.size() == 1)
            {
                __temp__.push_back(i);
                res.push_back(__temp__);
                __temp__.clear();
            }
        }

        return res;
    }

    std::vector<std::vector<int>> findEnterclosed(std::string str__, char ch)
    {
        std::vector<std::vector<int>> res;
        std::vector<int> __temp__;

        for (long int i{0}; i < str__.size(); i++)
        {
            if (str__[i] == ch && __temp__.size() == 0)
            {
                __temp__.push_back(i);
            }
            else if (str__[i] == ch && __temp__.size() == 1)
            {
                __temp__.push_back(i);
                res.push_back(__temp__);
                __temp__.clear();
            }
        }

        return res;
    }

    // Remove the substring between "i1" and "i2"
    void removeSubstr(std::string &str__, int i1, int i2)
    {
        std::string res{str__};
        std::string::iterator it{res.begin()};

        for (int i_{i1}; i_ < i2; i_++)
        {
            *(it + i_) = char(-1);
        }

        str__ = res;
    }

    // Read the content of "path_"
    // and returns a "std::string"
    std::optional<std::string> readF(std::string path_)
    {
        std::stringstream res;
        std::fstream f;
        f.open(path_);
        if (f.fail())
            return std::nullopt;

        res << f.rdbuf();
        f.close();
        return res.str();
    }

    enum WriteFileMode
    {
        OVERRIDE,
        APPEND
    };

    // Write `content` to `path_`.
    // Create a new file if `path_` does not exist.
    // Returns 0 if no errors occured, otherwise returns 1.
    int writeF(std::string path_, std::string content, WriteFileMode mode)
    {
        std::ofstream out_file;
        try
        {
            switch (mode)
            {
            case OVERRIDE:
                out_file.open(path_);
                break;
            case APPEND:
                out_file.open(path_, std::ios_base::app);
                break;
            }

            out_file << content;

            if (out_file.fail())
                return 1;

            out_file.exceptions(out_file.exceptions() | std::ios::failbit | std::ifstream::badbit);
        }
        catch (std::exception &e)
        {
            return 1;
        }

        out_file.close();
        return 0;
    }

    // Find all substrings that match with the regex
    // Returns a `std::vector` of `std::pair<uint64_t, uint64_t>`
    // of the each string start and last index
    std::vector<std::pair<uint64_t, uint64_t>> findStrPos(std::string str__, std::regex regexp)
    {
        std::string s{str__};
        std::vector<std::pair<uint64_t, uint64_t>> res;
        std::pair<uint64_t, uint64_t> __temp__;

        for (std::sregex_iterator it{std::sregex_iterator(s.begin(), s.end(), regexp)};
             it != std::sregex_iterator(); it++)
        {
            std::smatch match;
            match = *it;

            for (unsigned int i{0}; i < match.size(); i++)
            {
                __temp__ = {match.position(i), match.length(i) - 1};
                res.push_back(__temp__);
                __temp__ = {0, 0};
            }
        }

        return res;
    }

    // Check if the pointer "T" is an instance of "base"
    template <typename base, typename T>
    inline bool instanceOf(const T *)
    {
        return std::is_base_of<base, T>::value;
    }

    // Get members of "derived" class from "base" class pointer
    // Returns a pointer of type "derived"
    template <typename base, typename derived>
    derived *getDerivedFromBase(base *baseptr)
    {
        return static_cast<derived *>(baseptr);
    }

    template <typename T>
    bool isXinA(T x, T a[], int n)
    {
        int i;

        while (i < n && a[i] != x)
            i++;
        return i == n ? false : true;
    }

    template <typename T>
    bool isXinA(std::vector<T> a, T x)
    {
        int i;

        while (i < a.size() && a[i] != x)
            i++;
        return i == a.size() ? false : true;
    }

    template <typename T>
    std::vector<T> mergeArray(std::initializer_list<std::vector<T> *> vecs)
    {
        size_t size{0};
        for (auto v : vecs)
            size += v->size();

        std::vector<T> *res;
        res->reserve(size);
        for (auto v : vecs)
            res->insert(res->end(), v->begin(), v->end());

        return *res;
    }

    // Convert a string to an uppercase form
    std::string toUpper(std::string s)
    {
        std::string res;
        for (char c : s)
        {
            res.push_back(toupper(c));
        }
        return res;
    }

    // Convert a string to a lowercase form
    std::string toLower(std::string s)
    {
        std::string res;
        for (char c : s)
        {
            res.push_back(tolower(c));
        }
        return res;
    }

    // Verify if `c` is a white space/blank character
    inline bool isBlankChar(char c)
    {
        return (isspace(c) || c == char(-1) || c == char(32) || c == char(10) || c == char(13) || c == char(0) || c == ' ');
    }

    // Verify if `first` and `second` strings are the same.
    // If yes, returns `true`, otherwise `false`
    inline bool strComp(std::string first, std::string second)
    {
        return first == second;
    }

    std::string &replaceSubstr(std::string &str, std::string s1, std::string s2)
    {
        for (size_t pos = 0;; pos += s2.length())
        {
            pos = str.find(s1, pos);
            if (pos == std::string::npos)
                break;
            str.erase(pos, s1.length());
            str.insert(pos, s2);
        }

        return str;
    }

    // *Deprecated* [Replaced by `readConfig`]
    // Parse the content of a .cfg file
    std::map<std::string, std::string> parseConfig(std::string str)
    {
        std::vector<std::string> lines = bsc::split(str, '\n');
        std::map<std::string, std::string> res;
        for (std::string ln : lines)
        {
            std::vector<std::string> key_val = bsc::split(ln, '=');
            res[key_val[0]] = key_val[1];
        }
        return res;
    }

    std::fstream &gotoLine(std::fstream &file, uint64_t num)
    {
        file.seekg(std::ios::beg);
        for (uint64_t i = 0; i < num - 1 && !file.eof(); ++i)
        {
            file.ignore(std::numeric_limits<std::streamsize>::max(), '\n');
        }
        return file;
    }

    // Read a .cfg file and returns a map
    // containing key-pair values of the data
    // in the file
    auto readConfig(std::string path) -> std::map<std::string, std::string>
    {
#define READ_CONFIG_IGNORE_WS()          \
    while (std::isspace(issline.peek())) \
    {                                    \
        issline.get();                   \
    }
        std::map<std::string, std::string> result;
        auto file = std::ifstream(path, std::ios::in);
        std::string line;
        std::stringstream issline;
        while (!file.eof() && std::getline(file, line))
        {
            issline = std::stringstream(line);
            READ_CONFIG_IGNORE_WS()
            std::string key;
            std::string value;
            // Ignore lines that starts with a '#' (comments)
            if (issline.peek() == '#')
                continue;

            if (std::getline(issline, key, '='))
            {
                READ_CONFIG_IGNORE_WS()
                std::getline(issline, value);
                key.erase(remove_if(key.begin(), key.end(), isspace), key.end());
                result[key] = value;
            }
        }

        return result;
    }

    void print(std::string Message = "", char End = '\n')
    {
        std::cout << Message << End;
    }

    void print(double Fp, char End = '\n')
    {
        std::cout << std::to_string(Fp) << End;
    }

    void print(void *Ptr, char End = '\n')
    {
        std::cout << std::hex << Ptr << End;
    }

    template <typename T>
    std::string join(std::basic_string<T> list, std::string delim = " ")
    {
        if (list.size() <= 0)
            return "";

        std::stringstream ss;
        for (auto it = list.begin(); it != list.end(); it++)
        {
            ss << *it << (it == list.end() - 1 ? "" : delim);
        }
        return ss.str();
    }

    template <typename T>
    std::string join(std::initializer_list<T> list, std::string delim = " ")
    {
        if (list.size() <= 0)
        {
            return std::string();
        }

        std::stringstream ss;
        for (auto it = list.begin(); it != list.end(); it++)
        {
            ss << *it;
            if (it != list.end() - 1)
                ss << delim;
        }
        return ss.str();
    }

    template <typename T>
    std::string join(std::vector<T> list, std::string delim = " ")
    {
        if (list.size() <= 0)
        {
            return std::string();
        }

        std::stringstream ss;
        for (auto it = list.begin(); it != list.end(); it++)
        {
            ss << *it;
            if (it != list.end() - 1)
                ss << delim;
        }
        return ss.str();
    }

    // Transforms a vector<T> into a vector<_RetTp>
    // using a function
    template <typename T, typename _RetTp, typename _FnTp>
    auto transformTo(std::vector<T> list, _FnTp fn)
    {
        std::vector<_RetTp> ret;
        for (auto it = list.begin(); it != list.end(); it++)
        {
            ret.push_back(fn(*it));
        }
        return ret;
    }

    auto levenshteinDist(std::string a, std::string b, uint32_t asize, uint32_t bsize) -> uint32_t
    {
        if (asize == 0)
            return bsize;
        if (bsize == 0)
            return asize;

        if (a[asize - 1] == b[bsize - 1])
        {
            return levenshteinDist(a, b, asize - 1, bsize - 1);
        }

        return 1 + std::min(
                       levenshteinDist(a, b, asize, bsize - 1),
                       std::min(
                           levenshteinDist(a, b, asize - 1, bsize),
                           levenshteinDist(a, b, asize - 1, bsize - 1)));
    }

    // Does what you think it does
    bool isVowel(char c)
    {
        switch (tolower(c))
        {
        case 'a':
        case 'e':
        case 'i':
        case 'o':
        case 'u':
            return true;
        default:
            return false;
        }
    }

    bool startsWithVowel(std::string s)
    {
        return (!s.empty() ? isVowel(s.front()) : false);
    }

    // Return a string containing the current time in the HH:MM:SS form
    std::string getCurrentTimeAsStr(bool withSecs = true) {
        time_t now = time(NULL);
        tm *local_time = localtime(&now);
        std::stringstream ss;

        int hour = local_time->tm_hour;
        int min = local_time->tm_min;
        int sec = local_time->tm_sec;

        ss << hour << ":" << min << (withSecs ? ":" + std::to_string(sec) : "");
        return ss.str();
    }

    // Return a string containing the current date in the DD/MM/YYY form
    const std::string getCurrentDateAsStr() {
        time_t now = time(NULL);
        tm *local_time = localtime(&now);
        std::stringstream ss;

        int day = local_time->tm_mday;
        int month = local_time->tm_mon + 1;
        int year = local_time->tm_year + 1900;

        ss << day << "/" << month << "/" << year;
        return ss.str();
    }

    // Check if a floating-point value is an integer
    inline bool isDoubleAnInt(double v)
    {
        return !((v - (int64_t)floor(v)) > 0);
    }

    template <typename T>
    inline std::string intToHex(T val, std::string prefix = "0x")
    {
        std::stringstream ss;
        ss << prefix << std::hex << val;
        return ss.str();
    }

    /* The JSON sub-library for Basic */
    // This sub-library makes it easy to work
    // with JSON and JSON files.
    // It contains a few utility classes to operate
    // with JSON Objects.
    namespace JSON
    {
        enum class JSONValueType
        {
            JSON_UNKNOWN,
            JSON_OBJECT,
            JSON_NUMBER,
            JSON_STRING,
            JSON_ARRAY,
            JSON_BOOL
        };

        class JSONValue;
        class Object;
        class Number;
        class String;
        class Array;

        std::string format(std::string);

        class JSONValue {
        protected:
            JSONValueType mTag = JSONValueType::JSON_UNKNOWN;

        public:
            JSONValue() {
                mTag = JSONValueType::JSON_UNKNOWN;
            }

            virtual operator JSONValue() {
                return static_cast<JSONValue>(*this);
            }

            virtual ~JSONValue() {}


            JSONValueType getType()
            {
                return mTag;
            }

            virtual auto toString() -> std::string
            {
                return "<unimpl-tostr-json>";
            }

            virtual bool operator==(JSONValue rhs)
            {
                return this->mTag == rhs.mTag;
            }
        };

        // Represents a JSON String
        // e.g. "John Doe"
        class String : public JSONValue {
        protected:
            std::string mValue;

        public:
            String(std::string Data) : mValue(Data)
            {
                mTag = JSONValueType::JSON_STRING;
            }

            std::string getData()
            {
                return mValue;
            }

            std::string toString() override
            {
                return "\"" + mValue + "\"";
            }

            bool operator==(const String &rhs) const
            {
                return this->mValue == rhs.mValue;
            }
        };

        // Represents a JSON Array
        // e.g. ["file.txt", "main.elz", "src/source.cpp"]
        class Array : public JSONValue {
        private:
            std::vector<JSONValue *> mValues;

        public:
            Array(std::vector<JSONValue *> Values = {})
                : mValues(Values)
            {
                mTag = JSONValueType::JSON_ARRAY;
            }

            JSONValue *&at(uint64_t Index)
            {
                return mValues.at(Index);
            }

            Array &insert(JSONValue *Value)
            {
                mValues.push_back(Value);
                return *this;
            }

            std::string toString() override
            {
                std::stringstream ss;
                ss << "[ ";
                for (auto it = mValues.begin(); it != mValues.end(); it++)
                {
                    ss << (*it)->toString() << ((std::distance(mValues.begin(), it) >= mValues.size() - 1) ? "" : ", ");
                }
                ss << " ]";
                return ss.str();
            }
        };

        // Represents a JSON Number
        // e.g. 13912
        class Number : public JSONValue {
        private:
            double mValue;

        public:
            Number(double Value) : mValue(Value)
            {
                mTag = JSONValueType::JSON_NUMBER;
            }

            double getValue()
            {
                return mValue;
            }

            std::string toString() override
            {
                return (isDoubleAnInt(mValue) ? std::to_string((int64_t)mValue) : std::to_string(mValue));
            }
        };

        // Represents a boolean value (either `true` or `false`)
        class Boolean : public JSONValue {
        private:
            bool mValue = false;

        public:
            Boolean(bool Value) : mValue(Value)
            {
                mTag = JSONValueType::JSON_BOOL;
            }

            bool getValue() {
                return mValue;
            }

            std::string toString() override {
                return mValue ? "true" : "false";
            }
        };

        // Represents a JSON object
        // e.g. {
        //  "country": "UK",
        //  "currency": "pound"
        // }
        class Object : public JSONValue {
        protected:
            std::unordered_map<std::string, JSONValue *> mDic; // Dictionary of key-pair values

        public:
            Object(std::unordered_map<std::string, JSONValue *> Map) : mDic(Map)
            {
                mTag = JSONValueType::JSON_OBJECT;
            }

            Object()
            {
                mTag = JSONValueType::JSON_OBJECT;
            }

            // Convert the JSON Object a string
            std::string toString() override
            {
                std::stringstream ss;
                std::stack<std::pair<std::string, JSONValue *>> st;

                // Will put back in order the elements inside
                // the std::unordered_map
                for (auto it = mDic.begin(); it != mDic.end(); it++)
                {
                    st.push(*it);
                }

                ss << "{ ";
                while (!st.empty())
                {
                    auto it = st.top();
                    ss << "\"" << it.first << "\": " << it.second->toString() << ((st.size() <= 1) ? "" : ", ");
                    st.pop();
                }
                ss << " }";
                return ss.str();
            }

            // Object keys are unique in JSON.
            // The `setKey` function sets the value
            // of a specific key
            Object &setKey(std::string Key, JSONValue *Value)
            {
                mDic[Key] = Value;
                return *this;
            }

            JSONValue *getValueFromKey(std::string Key) {
                return mDic.at(Key);
            }

            // Check if the JSON File contains
            // a specific key
            bool hasKey(std::string Key)
            {
                return mDic.find(Key) != mDic.end();
            }

            JSONValue *operator[](std::string Key)
            {
                return getValueFromKey(Key);
            }

            const std::unordered_map<std::string, JSONValue *>::const_iterator begin() {
                return mDic.begin();
            }

            const std::unordered_map<std::string, JSONValue *>::const_iterator end() {
                return mDic.end();
            }

            const std::unordered_map<std::string, JSONValue *> keys_values() {
                return mDic;
            }
        };

        // The `JSONFile` class
        // The main class of the JSON sub-library
        // It represents a file (or a "module?")
        // where we can perform operations such as:
        // retrieving values, adding keys, saving to JSON, etc.
        class JSONFile
        {
        protected:
            Object *mMainObj = nullptr;
            STDFS::path mFilePath;

        public:
            JSONFile(STDFS::path FilePath, Object *MainObj = new Object)
                : mFilePath(FilePath), mMainObj(MainObj)
            {
                if (!STDFS::is_regular_file(FilePath)) {
                    throw STDFS::filesystem_error("bsc::JSON (JSONFile): File " + FilePath.string() + " not found. [FILE_NOT_FOUND]", FilePath, std::error_code());
                }
            }

            ~JSONFile() {
                delete mMainObj;
            }

            // Retrieves a value from the JSON file
            JSONValue *getValueFromKey(std::string Key)
            {
                if (mMainObj == nullptr) {
                    throw std::domain_error("bsc::JSON (JSONFile): Failed to get value from key. [MAIN_OBJ_NULL]");
                }

                return mMainObj->getValueFromKey(Key);
            }

            // Object keys are unique in JSON.
            // The `setKey` function sets the value
            // of a specific key
            JSONFile &setKey(std::string Key, JSONValue *Value)
            {
                if (mMainObj == nullptr)
                {
                    throw std::domain_error("bsc::JSON (JSONFile): Failed to insert key. [MAIN_OBJ_NULL]");
                }

                mMainObj->setKey(Key, Value);
                return *this;
            }

            JSONFile &setKey(std::string Key, int Value)
            {
                if (mMainObj == nullptr)
                {
                    throw std::domain_error("bsc::JSON (JSONFile): Failed to insert key. [MAIN_OBJ_NULL]");
                }

                mMainObj->setKey(Key, new Number(Value));
                return *this;
            }

            JSONFile &setKey(std::string Key, std::string Value)
            {
                if (mMainObj == nullptr)
                {
                    throw std::domain_error("bsc::JSON (JSONFile): Failed to insert key. [MAIN_OBJ_NULL]");
                }

                mMainObj->setKey(Key, new String(Value));
                return *this;
            }

            // Convert the JSON Object a string
            std::string toString()
            {
                if (mMainObj == nullptr)
                {
                    return std::string();
                }

                return mMainObj->toString();
            }

            // Writes the JSON Object to
            // the file
            void write()
            {
                std::string data = this->toString();
                data = bsc::JSON::format(data);
                std::ofstream(mFilePath) << data;
            }

            // Check if the JSON File contains
            // a specific key
            bool hasKey(std::string Key)
            {
                if (mMainObj == nullptr)
                {
                    return false;
                }

                return mMainObj->hasKey(Key);
            }

            JSONValue *operator[](std::string Key)
            {
                return mMainObj->operator[](Key);
            }

            static JSONFile create(STDFS::path Path)
            {
                if (!STDFS::is_regular_file(Path))
                {
                    std::ofstream(Path.string()) << "";
                }

                return JSONFile(Path);
            }
        };

        // Parses a JSON File and returns a `bsc::JSON::JSONFile`
        JSONFile parseFile(STDFS::path path)
        {
            if (!STDFS::is_regular_file(path))
            {
                throw STDFS::filesystem_error("bsc::JSON (parseFile): File not found. [FILE_NOT_FOUND]", path, std::error_code());
            }

            std::string ctn = readF(path.string()).value();
            if (ctn.empty())
                return JSONFile(path);

            uint64_t line = 1;
            uint64_t col = 0;

            auto it = ctn.begin();
            auto c = [&it]()
            {
                return *it;
            };
            auto advance = [&]()
            {
                if (c() == '\n')
                {
                    line++;
                    col = 0;
                }
                it++;
                col++;
            };
            auto skip_spaces = [&]()
            {
                while (isBlankChar(c()) || c() == '\t' || c() == '\n')
                {
                    advance();
                }
            };
            auto eat = [&](char ch)
            {
                if (c() != ch)
                {
                    throw std::invalid_argument("bsc::JSON (parseFile): Expected '" + std::string(1, ch) + "' at " + path.string() + ":" + std::to_string(line) + ":" + std::to_string(col));
                }
                else
                {
                    advance();
                }
            };
            std::function<JSONValue *()> parse_json_value;
            auto parse_json_string = [&]()
            {
                eat('"');
                std::string s;
                while (c() != '"')
                {
                    s.push_back(c());
                    advance();
                }
                eat('"');
                return new String(s);
            };
            auto parse_json_array = [&]()
            {
                Array *arr = new Array();
                eat('[');
                skip_spaces();
                while (it != ctn.end())
                {
                    if (c() == ']')
                    {
                        advance();
                        break;
                    }

                    JSONValue *val = parse_json_value();
                    arr->insert(val);
                    skip_spaces();

                    if (c() == ']')
                    {
                        advance();
                        break;
                    }
                    else
                    {
                        eat(',');
                        skip_spaces();
                    }
                }
                skip_spaces();
                return arr;
            };
            auto parse_json_number = [&]()
            {
                std::string n;
                do
                {
                    if (isdigit(c()) || c() == '.')
                    {
                        n.push_back(c());
                        advance();
                        continue;
                    }

                    break;
                } while (it != ctn.end());

                if (n.empty())
                {
                    throw std::invalid_argument("bsc::JSON (parseFile): Expected a number at " + path.string() + ":" + std::to_string(line) + ":" + std::to_string(col));
                }

                double val;
                try
                {
                    val = std::stod(n);
                }
                catch (std::invalid_argument &e)
                {
                    throw std::invalid_argument("bsc::JSON (parseFile): Expected a number at " + path.string() + ":" + std::to_string(line) + ":" + std::to_string(col));
                }
                catch (std::out_of_range &e)
                {
                    throw std::invalid_argument("bsc::JSON (parseFile): Expected a number at " + path.string() + ":" + std::to_string(line) + ":" + std::to_string(col));
                }

                return new Number(val);
            };
            auto parse_json_object = [&]()
            {
                Object *obj = new Object();
                skip_spaces();
                eat('{');
                skip_spaces();
                while (it != ctn.end())
                {
                    if (c() == '}')
                    {
                        advance();
                        break;
                    }

                    std::string key = parse_json_string()->getData();
                    skip_spaces();
                    eat(':');
                    skip_spaces();
                    JSONValue *val = parse_json_value();

                    obj->setKey(key, val);
                    skip_spaces();

                    if (c() == '}')
                    {
                        advance();
                        break;
                    }
                    else
                    {
                        eat(',');
                        skip_spaces();
                    }
                }
                return obj;
            };

            parse_json_value = [&]()
            {
                skip_spaces();
                if (c() == '{')
                {
                    return static_cast<JSONValue *>(parse_json_object());
                }
                else if (c() == '[')
                {
                    return static_cast<JSONValue *>(parse_json_array());
                }
                else if (c() == '"')
                {
                    return static_cast<JSONValue *>(parse_json_string());
                }
                else if (isdigit(c()))
                {
                    return static_cast<JSONValue *>(parse_json_number());
                }
                else
                {
                    throw std::invalid_argument("bsc::JSON (parseFile): Unexpected character '" + std::string(1, c()) + "' at " + path.string() + ":" + std::to_string(line) + ":" + std::to_string(col));
                }
                skip_spaces();
            };

            Object *mainObj = parse_json_object();
            JSONFile ctx{path, mainObj};

            return ctx;
        }

        // Format a string containing a JSON
        // Object, to a more readable form
        std::string format(std::string str)
        {
            std::stringstream ss;

            uint64_t indent = 0;
            auto it = str.begin();
            auto c = [&]()
            {
                if (it == str.end())
                    return char(EOF);
                return *it;
            };
            auto advance = [&]()
            {
                it++;
            };
            auto skip_spaces = [&]()
            {
                while (isBlankChar(c()) || c() == '\t' || c() == '\n')
                {
                    advance();
                }
            };
            auto get_indent = [&]()
            {
                return std::string(indent * 4, ' ');
            };

            while (it != str.end() && c() != EOF)
            {
                if (c() == '{')
                {
                    advance();
                    skip_spaces();
                    indent++;
                    ss << "{\n"
                       << get_indent();
                    skip_spaces();
                    continue;
                }

                if (c() == '"')
                {
                    advance();
                    ss << '"';
                    while (c() != '"' && c() != EOF)
                    {
                        ss << c();
                        advance();
                    }
                    advance();
                    ss << '"';
                    skip_spaces();
                    continue;
                }

                if (c() == ':')
                {
                    advance();
                    skip_spaces();
                    ss << ": ";
                    continue;
                }

                if (c() == ',')
                {
                    ss << ",\n"
                       << get_indent();
                    advance();
                    skip_spaces();
                    continue;
                }

                if (c() == '}')
                {
                    advance();
                    ss << "\n";
                    indent--;
                    ss << get_indent() << "}";
                    continue;
                }

                if (c() == '[')
                {
                    advance();
                    indent++;
                    ss << "[";
                    ss << '\n' << get_indent();
                    skip_spaces();
                    continue;
                }

                if (c() == ']')
                {
                    advance();
                    ss << "\n";
                    indent--;
                    ss << get_indent() << "]";
                    continue;
                }

                ss << c();
                advance();
            }

            return ss.str();
        }

        // Read a file, format it and then save it
        int formatFile(STDFS::path path)
        {
            if (!STDFS::is_regular_file(path))
                return -1;

            bsc::writeF(path.string(), format(readF(path.string()).value()), bsc::OVERRIDE);
            return 0;
        }
    }
}
