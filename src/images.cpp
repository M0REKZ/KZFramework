/*
    KZFramework
    Copyright (C) Benjamín Gajardo

    This file is part of KZFramework.

    KZFramework is free software: you can redistribute it and/or modify it under the terms of
    the GNU Lesser General Public License as published by the Free Software Foundation, either
    version 3 of the License, or (at your option) any later version.

    KZFramework is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY;
    without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
    See the GNU Lesser General Public License for more details.

    You should have received a copy of the GNU Lesser General Public License along with KZFramework.
    If not, see <https://www.gnu.org/licenses/>.
*/

#include <string>
#include <cmath>
#include "images.h"
#include "window.h"
#include "files.h"

#include <SDL3_rotozoom.h>

#include "rlsw_include.h"
#include "globals.h"

CKZImages KZImages;

unsigned int CKZImages::LoadImage(unsigned int img, const char * pimgname)
{
    if(LoadedImages.find(img) != LoadedImages.end())
        return img;

    std::string filename;

    if(pimgname)
    {
        filename = KZFiles.GetBasePath() + "data/images/" + pimgname + ".png";
    }
    else
    {
        filename = KZFiles.GetBasePath() + "data/images/" + std::to_string(img) + ".png";
    }

    SDL_Surface * pImg = SDL_LoadPNG(filename.c_str());

    if(pImg)
    {
        LoadedImages[img] = pImg;
        return img;
    }

    SDL_Log("ERROR: Could not load image %d %s!\n", img, filename.c_str());

    //0 on error
    return 0;
}

bool CKZImages::IsImageSlotBusy(unsigned int img)
{
    return LoadedImages.find(img) != LoadedImages.end();
}

void CKZImages::RenderImage(unsigned int img, int x_from, int y_from, int w_from, int h_from, int x_to, int y_to, int w_to, int h_to)
{
    if(LoadedImages.find(img) == LoadedImages.end())
    {
        SDL_Log("ERROR: Cant render image %d because it is not loaded!\n", img);
        return;
    }
    SDL_Rect srcrect = {x_from, y_from, w_from, h_from};
    SDL_Rect dstrect = {x_to, y_to, w_to, h_to};

    SDL_BlitSurfaceScaled(LoadedImages.at(img), &srcrect, KZWindow.pMainSurface, &dstrect, SDL_SCALEMODE_PIXELART);
}

void CKZImages::RenderRotoZoom(unsigned int img, int x_from, int y_from, int w_from, int h_from, int cx_to, int cy_to, double zoomx, double zoomy, double angle)
{
    if(LoadedImages.find(img) == LoadedImages.end())
    {
        SDL_Log("ERROR: Cant render image %d because it is not loaded!\n", img);
        return;
    }
    SDL_Surface *srcimg = LoadedImages.at(img);

    //SDL3_gfx does zoom weird, lets do it separately
    SDL_Surface *clipsurf = SDL_CreateSurface(w_from * std::abs(zoomx), h_from * std::abs(zoomy), srcimg->format);

    if(!clipsurf)
    {
        return;
    }

    SDL_Rect srcrect = {x_from, y_from, w_from, h_from};
    SDL_Rect desttemprect = {0, 0, clipsurf->w, clipsurf->h};
    SDL_BlitSurfaceScaled(srcimg, &srcrect, clipsurf, &desttemprect, SDL_SCALEMODE_PIXELART);

    SDL_Surface *newimg = rotozoomSurfaceXY(clipsurf, angle, zoomx > 0 ? 1 : -1, zoomy > 0 ? 1 : -1, SMOOTHING_OFF);

    if(newimg)
    {
        
        SDL_Rect dstrect = {cx_to - newimg->w / 2, cy_to - newimg->h / 2, 0, 0};

        SDL_BlitSurface(newimg, nullptr, KZWindow.pMainSurface, &dstrect);
        SDL_DestroySurface(newimg);
    }
    SDL_DestroySurface(clipsurf);
}

void CKZImages::KeepAreaAsImage(int x_from, int y_from, int w_from, int h_from, unsigned int destimg)
{
    SDL_Surface *clipsurf = SDL_CreateSurface(w_from, h_from, KZWindow.pMainSurface->format);
    if(!clipsurf)
    {
        return;
    }

    SDL_Rect srcrect = {x_from, y_from, w_from, h_from};
    SDL_BlitSurface(KZWindow.pMainSurface, &srcrect, clipsurf, nullptr);

    UnloadImage(destimg);
    LoadedImages[destimg] = clipsurf;
}

void CKZImages::UnloadAllImages()
{
    for(auto &image : LoadedImages)
    {
        SDL_DestroySurface(image.second);
    }
    LoadedImages.clear();
}

void CKZImages::UnloadImage(unsigned int img)
{
    if(LoadedImages.find(img) == LoadedImages.end())
    {
        return;
    }
    SDL_DestroySurface(LoadedImages[img]);
    LoadedImages.erase(img);
}

bool CKZImages::SaveImageAs(unsigned int img, const char * name)
{
    if(!KZGlobals.GetGameName()[0] || !KZGlobals.GetGameOrg()[0])
    {
         SDL_Log("ERROR: Set game name and org first");
        return false;
    }

    const char * ppath = KZFiles.GetSavesPath();
    if(!ppath || (ppath && !ppath[0]))
    {
        SDL_Log("Cant save image: Save path is not ready (set game name and game org to fix this)\n");
        return false;
    }

    if(!name)
        return false;
    if(!name[0])
        return false;
    if(LoadedImages.find(img) == LoadedImages.end())
    {
        return false;
    }
    std::string finalpath = std::string(ppath) + name;
    if(!SDL_SavePNG(LoadedImages[img], finalpath.c_str()))
    {
        SDL_Log("ERROR: Could not save image %d to %s !!!\n", img, name);
        return false;
    }
    return true;
}

unsigned int CKZImages::CopyImageFor3D(unsigned int img)
{
    if(LoadedImages.find(img) == LoadedImages.end())
    {
        SDL_Log("ERROR: Cant copy image %d for 3d because it is not loaded!\n", img);
        return 0;
    }
    Uint32 texture = 0;
    swGenTextures(1, &texture);
    swBindTexture(texture);
    swTexImage2D(LoadedImages[img]->w, LoadedImages[img]->h, SWformat::SW_RGBA, SWtype::SW_UNSIGNED_BYTE, LoadedImages[img]->pixels);
    //make sure it repeats if uv is out of texture
    swTexParameteri(SWtexparam::SW_TEXTURE_WRAP_S, SWwrap::SW_REPEAT);
    swTexParameteri(SWtexparam::SW_TEXTURE_WRAP_T, SWwrap::SW_REPEAT);

    return texture;
}

void CKZImages::Set3DImage(unsigned int img3d)
{
    swBindTexture(img3d);
}
