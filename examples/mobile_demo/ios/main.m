#import <UIKit/UIKit.h>

#include "../core_probe.h"

@interface ProbeSceneDelegate : UIResponder <UIWindowSceneDelegate>
@property(nonatomic, strong) UIWindow *window;
@end

@implementation ProbeSceneDelegate
- (void)scene:(UIScene *)scene
    willConnectToSession:(UISceneSession *)session
                 options:(UISceneConnectionOptions *)options {
  if (![scene isKindOfClass:[UIWindowScene class]]) return;
  int status = cgpui_mobile_probe();
  UILabel *label = [[UILabel alloc] init];
  label.backgroundColor = UIColor.systemBackgroundColor;
  label.textAlignment = NSTextAlignmentCenter;
  label.text = status == 0 ? @"CGPUI core: OK"
                           : [NSString stringWithFormat:@"CGPUI core: error %d", status];
  UIViewController *controller = [[UIViewController alloc] init];
  controller.view = label;
  self.window = [[UIWindow alloc] initWithWindowScene:(UIWindowScene *)scene];
  self.window.rootViewController = controller;
  [self.window makeKeyAndVisible];
  NSLog(@"CGPUIProbe status=%d iOS=%@", status, UIDevice.currentDevice.systemVersion);
}
@end

@interface ProbeAppDelegate : UIResponder <UIApplicationDelegate>
@end

@implementation ProbeAppDelegate
- (UISceneConfiguration *)application:(UIApplication *)application
    configurationForConnectingSceneSession:(UISceneSession *)session
                                   options:(UISceneConnectionOptions *)options {
  UISceneConfiguration *config =
      [[UISceneConfiguration alloc] initWithName:@"Probe" sessionRole:session.role];
  config.delegateClass = ProbeSceneDelegate.class;
  return config;
}
@end

int main(int argc, char *argv[]) {
  @autoreleasepool {
    return UIApplicationMain(argc, argv, nil, NSStringFromClass(ProbeAppDelegate.class));
  }
}
