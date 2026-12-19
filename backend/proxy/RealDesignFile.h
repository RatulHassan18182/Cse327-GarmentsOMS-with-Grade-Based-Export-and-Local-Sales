#ifndef REALDESIGNFILE_H
#define REALDESIGNFILE_H

#include <iostream>

#include "proxy/DesignFile.h"

using namespace std;

// Real subject
class RealDesignFile : public DesignFile
{
private:
    long long inquiryId;
    SavedDesignFile file;

    void load()
    {
        InquiryRepository repository;
        file = repository.designFileOf(inquiryId);
        cout << "Loading design file for inquiry: " << inquiryId << endl;
    }

public:
    RealDesignFile(long long id) : inquiryId(id)
    {
        load();
    }

    SavedDesignFile getDesign() const override
    {
        return file;
    }
};

#endif
