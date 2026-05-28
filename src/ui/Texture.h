#ifndef TEXTURE_H
#define TEXTURE_H

#include <string>

namespace Texture
{
    bool loadFromFile(const std::string &path, unsigned int &textureId, int &width, int &height);
}

#endif
