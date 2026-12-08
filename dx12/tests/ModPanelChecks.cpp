#include <windows.h>
#include <d3d12.h>
#include <dxgi.h>
#define XR_USE_PLATFORM_WIN32
#define XR_USE_GRAPHICS_API_D3D12
#include <openxr/openxr.h>
#include <openxr/openxr_platform.h>
#include "Dx12ModPanel.h"
#include <cstdio>
#include <cstdlib>

static unsigned calls{},creates{},acquires{},releases{},destroys{},nextImage{};static bool failWait{};static std::vector<int64_t> formats{DXGI_FORMAT_B8G8R8A8_UNORM_SRGB};
static void Check(bool v,const char* why){if(!v){fprintf(stderr,"FAIL %s\n",why);exit(1);}}
static void Near(float a,float b){Check(fabsf(a-b)<.0001f,"panel pose/size reference");}
extern "C" {
XRAPI_ATTR XrResult XRAPI_CALL xrEnumerateSwapchainFormats(XrSession,uint32_t capacity,uint32_t* count,int64_t* out){++calls;*count=uint32_t(formats.size());if(capacity)memcpy(out,formats.data(),formats.size()*sizeof(int64_t));return XR_SUCCESS;}
XRAPI_ATTR XrResult XRAPI_CALL xrCreateSwapchain(XrSession,const XrSwapchainCreateInfo* info,XrSwapchain* out){++calls;++creates;Check(info->width==ModMenu::Width&&info->height==ModMenu::Height&&info->arraySize==1,"one panel texture, no game eye replacement");*out=reinterpret_cast<XrSwapchain>(uintptr_t(77));return XR_SUCCESS;}
XRAPI_ATTR XrResult XRAPI_CALL xrEnumerateSwapchainImages(XrSwapchain,uint32_t capacity,uint32_t* count,XrSwapchainImageBaseHeader* out){++calls;*count=2;if(capacity){auto images=reinterpret_cast<XrSwapchainImageD3D12KHR*>(out);for(unsigned i=0;i<2;++i)images[i].texture=reinterpret_cast<ID3D12Resource*>(uintptr_t(0x1000+i*0x10));}return XR_SUCCESS;}
XRAPI_ATTR XrResult XRAPI_CALL xrAcquireSwapchainImage(XrSwapchain,const XrSwapchainImageAcquireInfo*,uint32_t* index){++calls;++acquires;*index=nextImage;return XR_SUCCESS;}
XRAPI_ATTR XrResult XRAPI_CALL xrWaitSwapchainImage(XrSwapchain,const XrSwapchainImageWaitInfo*){++calls;return failWait?XR_ERROR_RUNTIME_FAILURE:XR_SUCCESS;}
XRAPI_ATTR XrResult XRAPI_CALL xrReleaseSwapchainImage(XrSwapchain,const XrSwapchainImageReleaseInfo*){++calls;++releases;return XR_SUCCESS;}
XRAPI_ATTR XrResult XRAPI_CALL xrDestroySwapchain(XrSwapchain){++calls;++destroys;return XR_SUCCESS;}
}
int main(){
 ModOptions::Defaults(false);Dx12ModPanel panel;XrView eyes[2]{{XR_TYPE_VIEW},{XR_TYPE_VIEW}};for(auto& eye:eyes){eye.pose.orientation.w=1;eye.pose.position={1,1.6f,3};}
 auto session=reinterpret_cast<XrSession>(uintptr_t(1));auto local=reinterpret_cast<XrSpace>(uintptr_t(2)),view=reinterpret_cast<XrSpace>(uintptr_t(3));XrCompositionLayerQuad quad{XR_TYPE_COMPOSITION_LAYER_QUAD};unsigned uploads{};uint32_t uploadedPixel{};
 auto upload=[&](ID3D12Resource* resource,const uint32_t* pixels){Check(resource==reinterpret_cast<ID3D12Resource*>(uintptr_t(0x1000+nextImage*0x10)),"acquired panel image selected");++uploads;uploadedPixel=pixels[0];};
 Check(!panel.Copy(session,local,view,eyes,true,upload,quad)&&calls==0&&uploads==0,"closed menu has zero XR allocation/acquire/upload work");
 ModMenu::group=-1;ModMenu::Paint(ModMenu::Rows(),false);ModMenu::visible=true;const auto bgra=ModMenu::pixels[0];auto savedEyes=std::array<XrView,2>{eyes[0],eyes[1]};
 Check(panel.Copy(session,local,view,eyes,true,upload,quad)&&creates==1&&uploads==1&&acquires==releases,"lazy panel allocation and balanced first acquire/release");Check(uploadedPixel==bgra,"BGRA menu pixel order preserved");
 Check(quad.type==XR_TYPE_COMPOSITION_LAYER_QUAD&&quad.eyeVisibility==XR_EYE_VISIBILITY_BOTH&&quad.space==local&&quad.subImage.swapchain==reinterpret_cast<XrSwapchain>(uintptr_t(77)),"one anchored panel for both eyes");Near(quad.pose.position.x,1);Near(quad.pose.position.z,1);Near(quad.size.width,1.5f);Near(quad.size.height,1.5f*ModMenu::Height/ModMenu::Width);
 panel.Copy(session,local,view,eyes,true,upload,quad);Check(uploads==1,"unchanged acquired image revision has no GPU upload");nextImage=1;panel.Copy(session,local,view,eyes,true,upload,quad);Check(uploads==2&&uploadedPixel==bgra,"each swapchain image receives each new revision once");
 Check(!memcmp(savedEyes.data(),eyes,sizeof(eyes)),"source eye structures retained");
 for(auto& eye:eyes)eye.pose.position.x=4;panel.Copy(session,local,view,eyes,true,upload,quad);Near(quad.pose.position.x,1);++ModMenu::panelGeneration;panel.Copy(session,local,view,eyes,true,upload,quad);Near(quad.pose.position.x,4);
 panel.Stop();Check(destroys==1,"panel chain destroyed on stop");formats={DXGI_FORMAT_R8G8B8A8_UNORM_SRGB};nextImage=0;panel.Copy(session,local,view,eyes,true,upload,quad);const auto rgba=(bgra&0xff00ff00)|((bgra&0xff0000)>>16)|((bgra&0xff)<<16);Check(uploadedPixel==rgba,"RGBA runtime receives one channel swizzle");nextImage=1;panel.Copy(session,local,view,eyes,true,upload,quad);Check(uploadedPixel==rgba&&ModMenu::pixels[0]==bgra,"new acquired image cannot double-swizzle the cached CPU image");
 ModMenu::Paint(ModMenu::Rows(),false);failWait=true;auto releasesBefore=releases;Check(!panel.Copy(session,local,view,eyes,true,upload,quad)&&releases==releasesBefore+1&&panel.failures==1&&!ModMenu::State().open,"panel error releases its image and closes settings without replacing game eyes");auto callsBefore=calls;Check(!panel.Copy(session,local,view,eyes,true,upload,quad)&&calls==callsBefore,"faulted optional panel stops further XR work");panel.Stop();
 puts("PASS optional mod panel: zero work closed, lazy native D3D12 swapchain, per-image revisions, BGRA/RGBA, anchored/recentered pose, balanced release and isolated failure; no live OpenXR/game calls");
}
