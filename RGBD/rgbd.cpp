#include <librealsense2/rs.hpp>
#include <opencv2/highgui.hpp>
#include <opencv2/imgproc.hpp>
#include <algorithm>
#include <chrono>
#include <filesystem>
#include <iostream>
#include <csignal>

using namespace std;
namespace fs = std::filesystem;
constexpr int W=640, H=480;
volatile sig_atomic_t stopped=0;
cv::Point probe(W/2,H/2);

double medianZ(const cv::Mat& depth, double scale) {
    cv::Rect area(probe.x-5,probe.y-5,11,11);
    area &= cv::Rect(0,0,W,H);
    vector<uint16_t> values;
    for (auto v : cv::Mat_<uint16_t>(depth(area)))
        if (v) values.push_back(v);
    if (values.size()*2 < size_t(area.area())) return 0;
    sort(values.begin(),values.end());
    // Reject probes spanning foreground and background.
    double nearZ=values[values.size()/4]*scale;
    double farZ=values[3*values.size()/4]*scale;
    if (farZ-nearZ > max(0.1,0.1*nearZ)) return 0;
    return scale * (values[(values.size()-1)/2]+values[values.size()/2])/2;
}

void saveFrame(const cv::Mat& rgb, const cv::Mat& raw, const cv::Mat& aligned,
               const cv::Mat& preview, double scale, rs2_intrinsics k) {
    auto ms=chrono::duration_cast<chrono::milliseconds>(chrono::system_clock::now().time_since_epoch()).count();
    fs::path dir=fs::path("captures")/to_string(ms);
    fs::create_directories(dir);
    auto save=[&](string name,const cv::Mat& m){
        if (!cv::imwrite((dir/name).string(),m)) throw runtime_error("Cannot save "+name);
    };
    save("rgb.png",rgb);
    save("depth_raw.png",raw);
    save("depth_aligned.png",aligned);
    save("preview.jpg",preview);
    cv::FileStorage meta((dir/"info.json").string(),cv::FileStorage::WRITE);
    if (!meta.isOpened()) throw runtime_error("Cannot save metadata");
    meta<<"meters_per_unit"<<scale<<"color_fx"<<k.fx<<"color_fy"<<k.fy
        <<"color_cx"<<k.ppx<<"color_cy"<<k.ppy<<"probe_x"<<probe.x<<"probe_y"<<probe.y
        <<"median_z_m"<<medianZ(aligned,scale);
    cout<<"Saved "<<fs::absolute(dir)<<endl;
}

int main(int argc,char** argv) try {
    int limit=0;
    if(argc==3 && string(argv[1])=="--test" && stoi(argv[2])>0) limit=stoi(argv[2]);
    else if(argc!=1) { cerr<<"Usage: ./rgbd [--test N]"<<endl; return 2; }
    signal(SIGINT,[](int){stopped=1;});
    rs2::context ctx;
    rs2::config cfg;
    bool found=false;
    for(auto dev:ctx.query_devices()){
        string name=dev.get_info(RS2_CAMERA_INFO_NAME);
        if(name.find("D435")==string::npos) continue;
        cfg.enable_device(dev.get_info(RS2_CAMERA_INFO_SERIAL_NUMBER));
        cout<<name<<" USB "<<dev.get_info(RS2_CAMERA_INFO_USB_TYPE_DESCRIPTOR)<<endl;
        found=true;
        break;
    }
    if(!found) throw runtime_error("D435 unavailable. Check USB and permissions.");
    cfg.enable_stream(RS2_STREAM_COLOR,W,H,RS2_FORMAT_BGR8,30);
    cfg.enable_stream(RS2_STREAM_DEPTH,W,H,RS2_FORMAT_Z16,30);
    rs2::pipeline pipe(ctx);
    auto profile=pipe.start(cfg);
    auto k=profile.get_stream(RS2_STREAM_COLOR).as<rs2::video_stream_profile>().get_intrinsics();
    double scale=profile.get_device().first<rs2::depth_sensor>().get_depth_scale();
    cout<<"640x480 @ 30 Hz, meters/unit="<<scale<<endl;
    rs2::align align(RS2_STREAM_COLOR);
    const string title="D435 | RGB + aligned depth";
    if(!limit){
        cv::namedWindow(title,cv::WINDOW_AUTOSIZE);
        cv::setMouseCallback(title,[](int event,int x,int y,int,void*){
            if(event==cv::EVENT_LBUTTONDOWN && x>=0 && x<2*W && y>=0 && y<H) probe={x%W,y};
        });
    }
    for(int i=0;i<30 && !stopped;i++) pipe.wait_for_frames();
    auto start=chrono::steady_clock::now();
    int count=0;
    double sum=0;
    while(!stopped){
        auto frames=pipe.wait_for_frames();
        auto color=frames.get_color_frame();
        auto raw=frames.get_depth_frame();
        if(!color || !raw) throw runtime_error("Incomplete RGB-D frameset");
        auto depth=align.process(frames).get_depth_frame();
        if(!depth) throw runtime_error("Alignment failed");
        cv::Mat rgb(H,W,CV_8UC3,(void*)color.get_data(),color.get_stride_in_bytes());
        cv::Mat original(H,W,CV_16U,(void*)raw.get_data(),raw.get_stride_in_bytes());
        cv::Mat z(H,W,CV_16U,(void*)depth.get_data(),depth.get_stride_in_bytes());
        cv::Mat gray,heat,preview;
        z.convertTo(gray,CV_8U,-255*scale/4.8,255*5./4.8);
        cv::applyColorMap(gray,heat,cv::COLORMAP_JET);
        heat.setTo(cv::Scalar::all(0),z==0);
        cv::hconcat(rgb,heat,preview);
        double distance=medianZ(z,scale);
        double valid=100.*cv::countNonZero(z)/z.total();
        sum+=valid;
        double fps=++count/chrono::duration<double>(chrono::steady_clock::now()-start).count();
        string status=cv::format("(%d,%d) Z: ",probe.x,probe.y)+(distance?cv::format("%.3f m",distance):"N/A");
        string stats=cv::format("%.1f FPS   valid %.1f%%",fps,valid);
        for(int offset:{0,W}){
            cv::Point p=probe+cv::Point(offset,0);
            cv::rectangle(preview,p-cv::Point(5,5),p+cv::Point(5,5),{255,255,255},1);
        }
        auto label=[&](string s,int x){
            cv::putText(preview,s,{x,26},0,0.6,{},4,cv::LINE_AA);
            cv::putText(preview,s,{x,26},0,0.6,{255,255,255},1,cv::LINE_AA);
        };
        label(status+"   "+stats,10);
        label("Near 0.2m (red)    Far 5m (blue)    Black: invalid",W+10);
        if(count%30==0 || count==limit || (!limit && count==1)) cout<<count<<"  "<<status<<"  "<<stats<<endl;
        if(limit){
            if(count==limit){
                saveFrame(rgb,original,z,preview,scale,k);
                cout<<"Mean valid: "<<sum/count<<"%"<<endl;
                if(!sum) throw runtime_error("No valid depth");
                break;
            }
        } else {
            cv::imshow(title,preview);
            int key=cv::waitKey(1);
            if(key=='s') saveFrame(rgb,original,z,preview,scale,k);
            if(key=='q'||key==27||cv::getWindowProperty(title,cv::WND_PROP_VISIBLE)<1) break;
        }
    }
    pipe.stop();
    return 0;
} catch(const exception& e){
    cerr<<"RGBD error: "<<e.what()<<endl;
    return 1;
}
