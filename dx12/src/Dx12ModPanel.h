#pragma once
#include "ModMenu.h"

// One optional OpenXR composition layer. It never replaces a game eye or
// creates a game scene. The caller uploads on the existing fenced direct queue.
class Dx12ModPanel {
 XrSwapchain chain{};std::vector<XrSwapchainImageD3D12KHR> images;
 std::vector<uint64_t> uploaded;std::vector<uint32_t> pixels;
 uint64_t revision{},anchor{},poseGeneration{};XrPosef pose{};bool rgba{},fault{};
 static void X(XrResult result){if(XR_FAILED(result))throw HRESULT(E_FAIL);}
 void Prepare(XrSession session){
  uint32_t count{};X(xrEnumerateSwapchainFormats(session,0,&count,nullptr));std::vector<int64_t> formats(count);X(xrEnumerateSwapchainFormats(session,count,&count,formats.data()));
  DXGI_FORMAT chosen=DXGI_FORMAT_UNKNOWN;for(auto f:{DXGI_FORMAT_B8G8R8A8_UNORM_SRGB,DXGI_FORMAT_B8G8R8A8_UNORM,DXGI_FORMAT_R8G8B8A8_UNORM_SRGB,DXGI_FORMAT_R8G8B8A8_UNORM})if(std::find(formats.begin(),formats.end(),int64_t(f))!=formats.end()){chosen=f;break;}
  if(chosen==DXGI_FORMAT_UNKNOWN)throw HRESULT(DXGI_ERROR_UNSUPPORTED);rgba=chosen==DXGI_FORMAT_R8G8B8A8_UNORM||chosen==DXGI_FORMAT_R8G8B8A8_UNORM_SRGB;
  XrSwapchainCreateInfo sw{XR_TYPE_SWAPCHAIN_CREATE_INFO};sw.usageFlags=XR_SWAPCHAIN_USAGE_COLOR_ATTACHMENT_BIT|XR_SWAPCHAIN_USAGE_TRANSFER_DST_BIT;sw.format=chosen;sw.sampleCount=1;sw.width=ModMenu::Width;sw.height=ModMenu::Height;sw.faceCount=sw.arraySize=sw.mipCount=1;
  X(xrCreateSwapchain(session,&sw,&chain));X(xrEnumerateSwapchainImages(chain,0,&count,nullptr));if(!count)throw HRESULT(E_FAIL);images.resize(count,{XR_TYPE_SWAPCHAIN_IMAGE_D3D12_KHR});X(xrEnumerateSwapchainImages(chain,count,&count,reinterpret_cast<XrSwapchainImageBaseHeader*>(images.data())));uploaded.resize(count);
 }
public:
 std::atomic<uint64_t> frames{},uploads{},failures{};
 template<class Upload> bool Copy(XrSession session,XrSpace local,XrSpace view,const XrView* views,bool tracked,Upload upload,XrCompositionLayerQuad& quad){
  if(fault||!ModMenu::Image(pixels,revision,anchor))return false;
  bool acquired=false;uint32_t index{};
  try{
   if(pixels.size()!=size_t(ModMenu::Width)*ModMenu::Height)throw HRESULT(E_FAIL);if(!chain)Prepare(session);
   XrSwapchainImageAcquireInfo ac{XR_TYPE_SWAPCHAIN_IMAGE_ACQUIRE_INFO};X(xrAcquireSwapchainImage(chain,&ac,&index));acquired=true;XrSwapchainImageWaitInfo wait{XR_TYPE_SWAPCHAIN_IMAGE_WAIT_INFO};wait.timeout=XR_INFINITE_DURATION;X(xrWaitSwapchainImage(chain,&wait));if(index>=images.size())throw HRESULT(E_FAIL);
   if(uploaded[index]!=revision){if(rgba)for(auto& p:pixels)p=(p&0xff00ff00)|((p&0xff0000)>>16)|((p&0xff)<<16);upload(images[index].texture,pixels.data());if(rgba)for(auto& p:pixels)p=(p&0xff00ff00)|((p&0xff0000)>>16)|((p&0xff)<<16);uploaded[index]=revision;++uploads;}
   XrSwapchainImageReleaseInfo release{XR_TYPE_SWAPCHAIN_IMAGE_RELEASE_INFO};X(xrReleaseSwapchainImage(chain,&release));acquired=false;
   quad={XR_TYPE_COMPOSITION_LAYER_QUAD};quad.space=view;quad.eyeVisibility=XR_EYE_VISIBILITY_BOTH;quad.pose.orientation.w=1;const float distance=ModOptions::Get(ModOptions::Key::PanelDistance);quad.pose.position.z=-distance;
   if(tracked){if(poseGeneration!=anchor){auto q=views[0].pose.orientation;const float yaw=atan2f(2*(q.x*q.z+q.w*q.y),1-2*(q.x*q.x+q.y*q.y));pose.orientation={0,sinf(yaw*.5f),0,cosf(yaw*.5f)};pose.position={(views[0].pose.position.x+views[1].pose.position.x)*.5f-distance*sinf(yaw),(views[0].pose.position.y+views[1].pose.position.y)*.5f,(views[0].pose.position.z+views[1].pose.position.z)*.5f-distance*cosf(yaw)};poseGeneration=anchor;}quad.space=local;quad.pose=pose;}
   const float width=ModOptions::Get(ModOptions::Key::PanelWidth);quad.size={width,width*ModMenu::Height/ModMenu::Width};quad.subImage.swapchain=chain;quad.subImage.imageRect.extent={int32_t(ModMenu::Width),int32_t(ModMenu::Height)};++frames;return true;
  }catch(HRESULT){if(acquired){XrSwapchainImageReleaseInfo release{XR_TYPE_SWAPCHAIN_IMAGE_RELEASE_INFO};xrReleaseSwapchainImage(chain,&release);}fault=true;++failures;ModMenu::Open(false);ModCalibration::Cancel("Calibration cancelled: settings panel unavailable.");return false;}
 }
 void Stop(){if(chain)xrDestroySwapchain(chain);chain=XR_NULL_HANDLE;images.clear();uploaded.clear();pixels.clear();revision=anchor=poseGeneration=0;fault=false;}
};
