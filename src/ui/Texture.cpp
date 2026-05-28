#include "ui/Texture.h"

#define STB_IMAGE_IMPLEMENTATION
#include <stb_image.h>

#include <GLFW/glfw3.h>

bool Texture::loadFromFile(const std::string &path, unsigned int &textureId, int &width, int &height)
{
    int channels = 0;
    unsigned char *pixels = stbi_load(path.c_str(), &width, &height, &channels, 4);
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
