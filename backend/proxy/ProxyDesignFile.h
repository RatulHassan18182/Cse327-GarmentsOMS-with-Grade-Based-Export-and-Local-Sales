#ifndef PROXYDESIGNFILE_H
#define PROXYDESIGNFILE_H

#include "proxy/DesignFile.h"
#include "proxy/RealDesignFile.h"

using namespace std;

// Proxy
class ProxyDesignFile : public DesignFile
{
private:
    long long inquiryId;
    mutable RealDesignFile* realDesignFile;

public:
    ProxyDesignFile(long long id) : inquiryId(id), realDesignFile(nullptr) {}

    ~ProxyDesignFile()
    {
        delete realDesignFile;
    }

    ProxyDesignFile(const ProxyDesignFile&) = delete;
    ProxyDesignFile& operator=(const ProxyDesignFile&) = delete;

    SavedDesignFile getDesign() const override
    {
        if (realDesignFile == nullptr)
        {
            // lazy loading: the file is read from the database only on the first call
            realDesignFile = new RealDesignFile(inquiryId);
        }
        return realDesignFile->getDesign();
    }
};

#endif
