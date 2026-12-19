#ifndef DESIGNFILE_H
#define DESIGNFILE_H

#include "orders/InquiryRepository.h"

using namespace std;

// Subject interface
class DesignFile
{
public:
    virtual SavedDesignFile getDesign() const = 0;

    virtual ~DesignFile() = default;
};

#endif
