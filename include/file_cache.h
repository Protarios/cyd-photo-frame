#ifndef FILE_CACHE_H
#define FILE_CACHE_H

#include <vector>
#include <bitset>
#include <string>

class FileCache {
public:
    explicit FileCache(size_t maxCapacity = 1024);

    bool addFile(const std::string& path);
    void clear();
    size_t findPath(const std::string& path) const;
    void retain(const std::bitset<1024>& seen);

    std::string getCurrent() const;
    std::string getNext();
    std::string getPrevious();

    size_t size() const;
    size_t getIndex() const;
    bool setIndex(size_t index);
    bool isEmpty() const;
    std::string getAt(size_t index) const;

private:
    std::vector<std::string> m_files;
    size_t m_currentIndex;
    size_t m_maxCapacity;
};

#endif // FILE_CACHE_H
