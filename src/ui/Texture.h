#ifndef TEXTURE_H
#define TEXTURE_H

namespace Texture
{
    bool loadFromMemory(const unsigned char *data, int size, unsigned int &textureId, int &width, int &height);
}

#endif
