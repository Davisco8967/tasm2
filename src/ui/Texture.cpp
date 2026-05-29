#include "ui/Texture.h"

#define STB_IMAGE_IMPLEMENTATION
#include <stb_image.h>

#include <GLFW/glfw3.h>

static bool uploadTexture(unsigned char *pixels, int width, int height, unsigned int &textureId)
{
    if (pixels == nullptr)
    {
        return false;
    }

    GLuint generatedId = 0;
    glGenTextures(1, &generatedId);
    glBindTexture(GL_TEXTURE_2D, generatedId);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels);

    stbi_image_free(pixels);
    textureId = (unsigned int)generatedId;
    return true;
}

bool Texture::loadFromFile(const std::string &path, unsigned int &textureId, int &width, int &height)
{
    int channels = 0;
    unsigned char *pixels = stbi_load(path.c_str(), &width, &height, &channels, 4);
    return uploadTexture(pixels, width, height, textureId);
}

bool Texture::loadFromMemory(const unsigned char *data, int size, unsigned int &textureId, int &width, int &height)
{
    int channels = 0;
    unsigned char *pixels = stbi_load_from_memory(data, size, &width, &height, &channels, 4);
    return uploadTexture(pixels, width, height, textureId);
}
